#include <boost/ut.hpp>

#include <algorithm>
#include <cstdint>
#include <expected>
#include <format>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <gnuradio-4.0/DataSet.hpp>
#include <gnuradio-4.0/Exception.hpp>
#include <gnuradio-4.0/ccsds/Frames.hpp>
#include <gnuradio-4.0/ccsds/SpacePackets.hpp>
#include <gnuradio-4.0/testing/InitChecks.hpp>
#include <gnuradio-4.0/testing/TestSpans.hpp>

#include "RefusalChecks.hpp"

using Record = gr::DataSet<std::uint8_t>;
using gr::blocks::testing::span::InputSpan;
using gr::blocks::testing::span::OutputSpan;
using qa_ccsds::expectRefused;
using qa_ccsds::reasonFor;
using qa_ccsds::refusedAtSetup;

namespace {

/// Writes the first `count` octets of a built header over the front of `into`. Returns false when the build refused.
template<typename Octets>
bool put(const std::expected<Octets, gr::ccsds::WriteStatus>& built, std::span<std::uint8_t> into, std::size_t count = std::tuple_size_v<Octets>) {
    if (!built) {
        return false;
    }
    std::copy_n(built->begin(), count, into.begin());
    return true;
}

template<typename TBlock>
[[nodiscard]] TBlock make(gr::property_map settings) {
    TBlock block(std::move(settings));
    if (const auto setup = block.check({}); !setup.has_value()) {
        throw gr::exception(std::format("the block refused its settings: {}", gr::settings::describeRejected(setup.error())));
    }
    return block;
}

[[nodiscard]] Record recordOf(std::vector<std::uint8_t> bytes, gr::property_map meta = {}) {
    Record record;
    record.signal_values = std::move(bytes);
    record.extents.push_back(static_cast<std::int32_t>(record.signal_values.size()));
    record.signal_names.emplace_back("payload");
    record.meta_information.push_back(std::move(meta));
    record.timing_events.emplace_back();
    return record;
}

[[nodiscard]] const gr::property_map& metaOf(const Record& record) {
    static const gr::property_map kEmpty{};
    return record.meta_information.empty() ? kEmpty : record.meta_information.front();
}

[[nodiscard]] gr::Size_t metaSize(const Record& record, std::string_view key) {
    const auto& map   = metaOf(record);
    const auto  entry = map.find(gr::property_map::key_type(key));
    return entry == map.end() ? gr::Size_t{0xFFFFFFFFU} : entry->second.value_or(gr::Size_t{0xFFFFFFFFU});
}

[[nodiscard]] bool metaHas(const Record& record, std::string_view key) { return metaOf(record).find(gr::property_map::key_type(key)) != metaOf(record).end(); }

[[nodiscard]] std::string metaString(const Record& record, std::string_view key) {
    const auto& map   = metaOf(record);
    const auto  entry = map.find(gr::property_map::key_type(key));
    return entry == map.end() ? std::string{} : entry->second.value_or(std::string{});
}

[[nodiscard]] bool metaBool(const Record& record, std::string_view key) {
    const auto& map   = metaOf(record);
    const auto  entry = map.find(gr::property_map::key_type(key));
    return entry != map.end() && entry->second.value_or(false);
}

/// One-in, one-out drive over a whole input vector at once, room sized generously.
template<typename TBlock>
[[nodiscard]] std::vector<Record> drive1(TBlock& block, std::span<const Record> in, std::size_t room = 64UZ) {
    std::vector<Record> scratch(room);
    InputSpan<Record>   inSpan(in);
    OutputSpan<Record>  outSpan{std::span<Record>(scratch)};
    std::ignore = block.processBulk(inSpan, outSpan);
    scratch.resize(outSpan.count);
    return scratch;
}

/// What a TM decode published on each of its three ports in one call.
struct TmPorts {
    std::vector<Record> out{};
    std::vector<Record> sh{};
    std::vector<Record> ocf{};
};

/// Drives a TM decode with the two optional ports connected or not. An unconnected port must publish nothing and
/// count everything.
template<typename TBlock>
[[nodiscard]] TmPorts driveTm(TBlock& block, std::span<const Record> in, bool shConnected = true, bool ocfConnected = true, std::size_t room = 64UZ) {
    std::vector<Record> outBuf(room);
    std::vector<Record> shBuf(room);
    std::vector<Record> ocfBuf(room);
    InputSpan<Record>   inSpan(in);
    OutputSpan<Record>  outSpan{std::span<Record>(outBuf)};
    OutputSpan<Record>  shSpan{std::span<Record>(shBuf), 0UZ, nullptr, shConnected};
    OutputSpan<Record>  ocfSpan{std::span<Record>(ocfBuf), 0UZ, nullptr, ocfConnected};
    std::ignore = block.processBulk(inSpan, outSpan, shSpan, ocfSpan);

    TmPorts ports;
    ports.out.assign(outBuf.begin(), outBuf.begin() + static_cast<std::ptrdiff_t>(outSpan.count));
    ports.sh.assign(shBuf.begin(), shBuf.begin() + static_cast<std::ptrdiff_t>(shSpan.count));
    ports.ocf.assign(ocfBuf.begin(), ocfBuf.begin() + static_cast<std::ptrdiff_t>(ocfSpan.count));
    return ports;
}

/// The TM primary header the refusal, gap and channel scenes each vary one field of.
[[nodiscard]] gr::ccsds::TmPrimaryHeader tmHeader(std::uint8_t vcid, std::uint8_t mcCount, std::uint8_t vcCount) {
    return gr::ccsds::TmPrimaryHeader{.version = 0,
        .spacecraft_id                         = 1,
        .virtual_channel                       = vcid,
        .ocf_present                           = false,
        .master_frame_count                    = mcCount,
        .vc_frame_count                        = vcCount, //
        .secondary_header                      = false,
        .sync_flag                             = false,
        .packet_order                          = false,
        .segment_length_id                     = 3,
        .first_header_pointer                  = 0};
}

/// A TM frame of `frameLength` octets, the header written over a zero-filled record.
[[nodiscard]] std::vector<std::uint8_t> tmFrame(const gr::ccsds::TmPrimaryHeader& header, std::size_t frameLength) {
    std::vector<std::uint8_t> frame(frameLength, 0U);
    std::ignore = put(gr::ccsds::writeTmPrimaryHeader(header), frame);
    return frame;
}

} // namespace

const boost::ut::suite<"CcsdsFrames"> ccsdsFramesTests = [] {
    using namespace boost::ut;
    using namespace gr::ccsds;
    using namespace gr::blocks::ccsds;

    // ---- every decode refusal under its own counter, each followed by a record that decodes ----

    "TmFrameDecode refuses each way and recovers on the next record"_test = [] {
        auto block = make<TmFrameDecode>({{"frame_length", gr::Size_t{20}}});

        const std::vector<std::uint8_t> tooShort(10UZ, 0U);
        std::vector<std::uint8_t>       wrongVersion = tmFrame(tmHeader(0U, 0U, 0U), 20UZ);
        wrongVersion[0] |= 0x40U; // sets bit 1 of the version field, making TFVN '01'

        // a secondary header length field of 0 describes a one-octet header with no data field, which 4.1.3.2.3.2
        // against 4.1.3.1.3 makes structurally impossible
        TmPrimaryHeader shHeader        = tmHeader(0U, 0U, 0U);
        shHeader.secondary_header       = true;
        std::vector<std::uint8_t> badSh = tmFrame(shHeader, 20UZ);
        expect(put(writeTmSecondaryHeaderId(TmSecondaryHeaderId{.version = 0, .length = 0}), std::span<std::uint8_t>(badSh).subspan(kTmPrimaryHeaderSize)));

        // 6 primary + 14 secondary + 4 OCF is 24 octets of overhead in a 20-octet frame, so no data field survives
        TmPrimaryHeader geometryHeader        = tmHeader(0U, 0U, 0U);
        geometryHeader.secondary_header       = true;
        geometryHeader.ocf_present            = true;
        std::vector<std::uint8_t> badGeometry = tmFrame(geometryHeader, 20UZ);
        expect(put(writeTmSecondaryHeaderId(TmSecondaryHeaderId{.version = 0, .length = 13}), std::span<std::uint8_t>(badGeometry).subspan(kTmPrimaryHeaderSize)));

        // 4.1.2.7.5.2 admits only '11' as segment length identifier under a zero sync flag.
        // The frame is reported, not refused.
        TmPrimaryHeader reservedHeader           = tmHeader(0U, 0U, 0U);
        reservedHeader.segment_length_id         = 1U;
        const std::vector<std::uint8_t> reserved = tmFrame(reservedHeader, 20UZ);
        const std::vector<std::uint8_t> good     = tmFrame(tmHeader(0U, 1U, 1U), 20UZ);

        const std::vector<Record> records{recordOf(tooShort), recordOf(wrongVersion), recordOf(badSh), recordOf(badGeometry), recordOf(reserved), recordOf(good)};
        const TmPorts             ports = driveTm(block, records, false, false);

        expect(eq(ports.out.size(), 2UZ)) << "the reserved-violation frame and the well-formed one publish; the four refusals publish nothing";
        expect(eq(block.nRefusedShort, std::uint64_t{1}));
        expect(eq(block.nWrongVersion, std::uint64_t{1}));
        expect(eq(block.nBadSecondaryHeader, std::uint64_t{1}));
        expect(eq(block.nBadGeometry, std::uint64_t{1}));
        expect(eq(block.nReservedViolations, std::uint64_t{1}));
        expect(eq(block.nFrames, std::uint64_t{2}));
        expect(eq(block.nDuplicateFrames, std::uint64_t{0}));
        expect(eq(block.nFramesLost, std::uint64_t{0})) << "a refused frame never enters the gap state, so the two published frames are continuous";
    };

    "a secondary header identification of another version is refused"_test = [] {
        auto            block                  = make<TmFrameDecode>({{"frame_length", gr::Size_t{20}}});
        TmPrimaryHeader shHeader               = tmHeader(0U, 0U, 0U);
        shHeader.secondary_header              = true;
        std::vector<std::uint8_t> otherVersion = tmFrame(shHeader, 20UZ);
        otherVersion[kTmPrimaryHeaderSize]     = 0x43U; // version '01', length field 3
        std::vector<std::uint8_t> versionZero  = otherVersion;
        versionZero[kTmPrimaryHeaderSize]      = 0x03U; // version '00', length field 3
        const TmPorts ports                    = driveTm(block, std::vector<Record>{recordOf(otherVersion), recordOf(versionZero)}, false, false);
        expect(eq(ports.out.size(), 1UZ));
        expect(eq(block.nBadSecondaryHeader, std::uint64_t{1}));
        expect(eq(block.nSecondaryHeaders, std::uint64_t{1}));
        expect(eq(block.nFrames, std::uint64_t{1}));
    };

    "the spacecraft filter and the crc gate are counted drops"_test = [] {
        auto block = make<TmFrameDecode>({{"frame_length", gr::Size_t{20}}, {"spacecraft_id", gr::Size_t{1}}, {"require_crc_ok", true}});

        TmPrimaryHeader elsewhere = tmHeader(0U, 0U, 0U);
        elsewhere.spacecraft_id   = 2U;

        const std::vector<Record> records{
            recordOf(tmFrame(elsewhere, 20UZ)),                                 //
            recordOf(tmFrame(tmHeader(0U, 0U, 0U), 20UZ), {{"crc_ok", false}}), //
            recordOf(tmFrame(tmHeader(0U, 1U, 1U), 20UZ), {{"crc_ok", true}}),  //
            recordOf(tmFrame(tmHeader(0U, 2U, 2U), 20UZ)),                      // no crc_ok key, no check claimed, and the record passes
        };
        const TmPorts ports = driveTm(block, records, false, false);

        expect(eq(ports.out.size(), 2UZ));
        expect(eq(block.nFilteredScid, std::uint64_t{1}));
        expect(eq(block.nCrcFailed, std::uint64_t{1}));
        expect(eq(block.nFrames, std::uint64_t{2})) << "the record with no crc_ok key decodes";
    };

    "AosFrameDecode refuses a truncated record and TM's version number"_test = [] {
        auto block = make<AosFrameDecode>({{"frame_length", gr::Size_t{30}}, {"data_unit", std::string("m_pdu")}});

        std::vector<std::uint8_t> good(30UZ, 0U);
        const AosPrimaryHeader    header{.version = 1, .spacecraft_id = 7, .virtual_channel = 3, .vc_frame_count = 0, .replay = false, .vc_count_cycle_used = false, .reserved = 0, .vc_count_cycle = 0, .has_fhec = false, .frame_header_error_control = 0};
        expect(put(writeAosPrimaryHeader(header), good, aosPrimaryHeaderOctets(header.has_fhec)));
        expect(put(writeMpduHeader(MpduHeader{.reserved = 0, .first_header_pointer = 0}), std::span<std::uint8_t>(good).subspan(kAosPrimaryHeaderSize)));

        const std::vector<std::uint8_t> truncated(good.begin(), good.begin() + 20);
        std::vector<std::uint8_t>       tmVersion = good;
        tmVersion[0] &= 0x3FU; // clears the version field to '00', which is TM's and not AOS's

        const std::vector<Record> records{recordOf(truncated), recordOf(tmVersion), recordOf(good)};
        std::vector<Record>       outBuf(8UZ), ocfBuf(8UZ);
        InputSpan<Record>         inSpan{std::span<const Record>(records)};
        OutputSpan<Record>        outSpan{std::span<Record>(outBuf)};
        OutputSpan<Record>        ocfSpan{std::span<Record>(ocfBuf), 0UZ, nullptr, false};
        std::ignore = block.processBulk(inSpan, outSpan, ocfSpan);

        expect(eq(outSpan.count, std::size_t{1})) << "only the well-formed frame publishes";
        expect(eq(block.nRefusedShort, std::uint64_t{1}));
        expect(eq(block.nWrongVersion, std::uint64_t{1}));
        expect(eq(block.nFrames, std::uint64_t{1}));
    };

    "TcFrameDecode refuses a short record, a length past its end and a frame with no data field"_test = [] {
        TcFrameDecode block;
        std::ignore = block.check({});

        const auto frameOf = [](std::uint16_t lengthField, std::size_t octets) {
            const TcPrimaryHeader     header{.version = 0, .bypass = false, .control_command = false, .reserved = 0, .spacecraft_id = 1, .virtual_channel = 1, .frame_length = lengthField, .sequence_number = 0};
            std::vector<std::uint8_t> frame(octets, 0U);
            std::ignore = put(writeTcPrimaryHeader(header), frame);
            return frame;
        };

        const std::vector<std::uint8_t> tooShort(3UZ, 0U);                 // fewer octets than the five-octet header
        const std::vector<std::uint8_t> claimsMore   = frameOf(29U, 10UZ); // a declared total of 30 octets in a 10-octet record
        const std::vector<std::uint8_t> noData       = frameOf(4U, 6UZ);   // a declared total of 5 octets is the header alone
        std::vector<std::uint8_t>       wrongVersion = frameOf(9U, 10UZ);
        wrongVersion[0] |= 0x40U;
        const std::vector<std::uint8_t> good = frameOf(9U, 10UZ); // a declared total of 10 octets, five of them data field

        const std::vector<Record> out = drive1(block, std::vector<Record>{recordOf(tooShort), recordOf(claimsMore), recordOf(noData), recordOf(wrongVersion), recordOf(good)});

        expect(eq(out.size(), 1UZ));
        expect(eq(block.nRefusedShort, std::uint64_t{2})) << "the three-octet record and the one whose declared length runs past its end";
        expect(eq(block.nBadGeometry, std::uint64_t{1}));
        expect(eq(block.nWrongVersion, std::uint64_t{1}));
        if (out.size() == 1UZ) {
            expect(eq(out[0].signal_values.size(), std::size_t{5}));
        }
    };

    "AosFrameDecode reads the M_PDU pointer and shrinks the zone by two octets"_test = [] {
        auto block = make<AosFrameDecode>({{"frame_length", gr::Size_t{30}}, {"data_unit", std::string("m_pdu")}});

        std::vector<std::uint8_t> frame(30UZ, 0U);
        AosPrimaryHeader          header{.version = 1, .spacecraft_id = 7, .virtual_channel = 3, .vc_frame_count = 0, .replay = false, .vc_count_cycle_used = false, .reserved = 0, .vc_count_cycle = 0, .has_fhec = false, .frame_header_error_control = 0};
        expect(put(writeAosPrimaryHeader(header), frame, aosPrimaryHeaderOctets(header.has_fhec)));
        MpduHeader mpdu{.reserved = 0, .first_header_pointer = 5};
        expect(put(writeMpduHeader(mpdu), std::span<std::uint8_t>(frame).subspan(kAosPrimaryHeaderSize)));

        const std::vector<Record> aosRecords{recordOf(frame)};
        std::vector<Record>       outBuf(4UZ), ocfBuf(4UZ);
        InputSpan<Record>         inSpan{std::span<const Record>(aosRecords)};
        OutputSpan<Record>        outSpan{std::span<Record>(outBuf)};
        OutputSpan<Record>        ocfSpan{std::span<Record>(ocfBuf), 0UZ, nullptr, false};
        std::ignore = block.processBulk(inSpan, outSpan, ocfSpan);
        const std::vector<Record> out(outBuf.begin(), outBuf.begin() + static_cast<std::ptrdiff_t>(outSpan.count));
        expect(eq(out.size(), 1UZ));
        if (out.size() == 1UZ) {
            expect(eq(out[0].signal_values.size(), std::size_t{30 - 6 - 2}));
            expect(eq(metaSize(out[0], "ccsds_first_header_pointer"), gr::Size_t{5}));
        }
    };

    "TcFrameDecode is self-describing and counts trailing octets"_test = [] {
        TcFrameDecode block;
        std::ignore = block.check({});

        TcPrimaryHeader           header{.version = 0, .bypass = false, .control_command = false, .reserved = 0, .spacecraft_id = 1, .virtual_channel = 1, .frame_length = 9, .sequence_number = 0}; // total 10 octets
        std::vector<std::uint8_t> frame(15UZ, 0xAAU);                                                                                                                                                // five octets of trailing surplus
        expect(put(writeTcPrimaryHeader(header), frame));

        const std::vector<Record> out = drive1(block, std::vector<Record>{recordOf(frame)});
        expect(eq(out.size(), 1UZ));
        if (out.size() == 1UZ) {
            expect(eq(out[0].signal_values.size(), std::size_t{5})); // 10 - 5 (header)
        }
        expect(eq(block.nTrailingOctets, std::uint64_t{5}));
    };

    "the secondary header and OCF ports"_test = [] {
        auto block = make<TmFrameDecode>({{"frame_length", gr::Size_t{6 + 20 + 10 + 4}}});

        std::vector<std::uint8_t> frame(6 + 20 + 10 + 4, 0U);
        TmPrimaryHeader           header{.version = 0, .spacecraft_id = 1, .virtual_channel = 0, .ocf_present = true, .master_frame_count = 0, .vc_frame_count = 0, .secondary_header = true, .sync_flag = false, .packet_order = false, .segment_length_id = 3, .first_header_pointer = 0};
        expect(put(writeTmPrimaryHeader(header), frame));
        TmSecondaryHeaderId shId{.version = 0, .length = 19}; // 20-octet secondary header, 19 octets of data after the id octet
        expect(put(writeTmSecondaryHeaderId(shId), std::span<std::uint8_t>(frame).subspan(kTmPrimaryHeaderSize)));
        Clcw clcw{.control_word_type = false, .version = 0, .status = 0, .cop_in_effect = 0, .virtual_channel = 0, .reserved = 0, .no_rf_available = false, .no_bit_lock = false, .lockout = false, .wait = false, .retransmit = false, .farm_b_counter = 0, .reserved_bit = 0, .report_value = 0};
        expect(put(writeClcw(clcw), std::span<std::uint8_t>(frame).last(4UZ)));

        std::vector<Record>       outBuf(4UZ);
        std::vector<Record>       shBuf(4UZ);
        std::vector<Record>       ocfBuf(4UZ);
        const std::vector<Record> in{recordOf(frame)};
        InputSpan<Record>         inSpan{std::span<const Record>(in)};
        OutputSpan<Record>        outSpan{std::span<Record>(outBuf)};
        OutputSpan<Record>        shSpan{std::span<Record>(shBuf)};
        OutputSpan<Record>        ocfSpan{std::span<Record>(ocfBuf)};
        std::ignore = block.processBulk(inSpan, outSpan, shSpan, ocfSpan);

        expect(eq(outSpan.count, std::size_t{1}));
        expect(eq(shSpan.count, std::size_t{1}));
        expect(eq(ocfSpan.count, std::size_t{1}));
        if (outSpan.count == 1UZ) {
            expect(eq(outBuf[0].signal_values.size(), std::size_t{10}));
        }
        if (shSpan.count == 1UZ) {
            expect(eq(shBuf[0].signal_values.size(), std::size_t{19})) << "20 - 1 octets of secondary header data";
        }
        if (ocfSpan.count == 1UZ) {
            expect(eq(metaSize(ocfBuf[0], "ccsds_ocf_type"), gr::Size_t{0}));
            expect(metaHas(ocfBuf[0], "ccsds_clcw_version"));
            expect(eq(metaString(ocfBuf[0], "protocol"), std::string("ccsds/clcw")));
        }
    };

    "both optional ports unconnected, and the Type-2 reports"_test = [] {
        constexpr gr::Size_t kFrameLength = 6U + 20U + 10U + 4U;

        const auto frameWithOcf = [](std::span<const std::uint8_t> ocfOctets) {
            std::vector<std::uint8_t> frame(kFrameLength, 0U);
            const TmPrimaryHeader     header{.version = 0, .spacecraft_id = 1, .virtual_channel = 0, .ocf_present = true, .master_frame_count = 0, .vc_frame_count = 0, .secondary_header = true, .sync_flag = false, .packet_order = false, .segment_length_id = 3, .first_header_pointer = 0};
            std::ignore = put(writeTmPrimaryHeader(header), frame);
            std::ignore = put(writeTmSecondaryHeaderId(TmSecondaryHeaderId{.version = 0, .length = 19}), std::span<std::uint8_t>(frame).subspan(kTmPrimaryHeaderSize));
            std::ranges::copy(ocfOctets, frame.end() - static_cast<std::ptrdiff_t>(kOcfSize));
            return frame;
        };

        // an unconnected optional port publishes nothing, and the counters still report what was there
        {
            auto                            block = make<TmFrameDecode>({{"frame_length", kFrameLength}});
            const std::vector<std::uint8_t> clcw{0x00U, 0x00U, 0x00U, 0x00U};
            const TmPorts                   ports = driveTm(block, std::vector<Record>{recordOf(frameWithOcf(clcw))}, false, false);
            expect(eq(ports.out.size(), 1UZ));
            expect(eq(ports.sh.size(), 0UZ));
            expect(eq(ports.ocf.size(), 0UZ));
            expect(eq(block.nSecondaryHeaders, std::uint64_t{1})) << "counted although no port carried it";
            expect(eq(block.nOcfRecords, std::uint64_t{1}));
            expect(eq(block.nFrames, std::uint64_t{1}));
        }

        // bit 0 set makes the field a Type-2 report and bit 1 then says whether it is the SDLS one, 4.1.5.4 and 4.1.5.5
        {
            auto                            block = make<TmFrameDecode>({{"frame_length", kFrameLength}});
            const std::vector<std::uint8_t> sdls{0xC0U, 0x11U, 0x22U, 0x33U};
            const TmPorts                   ports = driveTm(block, std::vector<Record>{recordOf(frameWithOcf(sdls))});
            expect(eq(ports.ocf.size(), 1UZ));
            if (ports.ocf.size() == 1UZ) {
                expect(eq(metaSize(ports.ocf[0], "ccsds_ocf_type"), gr::Size_t{1}));
                expect(eq(metaString(ports.ocf[0], "protocol"), std::string("ccsds/ocf"))) << "a Type-2 report is not a control link word and is not labeled one";
                expect(metaHas(ports.ocf[0], "ccsds_ocf_sdls"));
                expect(metaBool(ports.ocf[0], "ccsds_ocf_sdls"));
                expect(!metaHas(ports.ocf[0], "ccsds_clcw_version")) << "none of the eleven CLCW keys is written for a Type-2 report";
                expect(!metaHas(ports.ocf[0], "ccsds_clcw_report_value"));
                expect(that % (ports.ocf[0].signal_values == sdls)) << "the four octets cross whole, the report's contents being the SDLS protocol's";
            }
        }
        {
            auto                            block = make<TmFrameDecode>({{"frame_length", kFrameLength}});
            const std::vector<std::uint8_t> project{0x80U, 0x11U, 0x22U, 0x33U};
            const TmPorts                   ports = driveTm(block, std::vector<Record>{recordOf(frameWithOcf(project))});
            expect(eq(ports.ocf.size(), 1UZ));
            if (ports.ocf.size() == 1UZ) {
                expect(eq(metaSize(ports.ocf[0], "ccsds_ocf_type"), gr::Size_t{1}));
                expect(metaHas(ports.ocf[0], "ccsds_ocf_sdls")) << "the bool is written for every Type-2 report, true or false";
                expect(!metaBool(ports.ocf[0], "ccsds_ocf_sdls"));
            }
        }
        // a Type-1 field with CLCW version '01' is a control word of another kind
        {
            auto                            block = make<TmFrameDecode>({{"frame_length", kFrameLength}});
            const std::vector<std::uint8_t> otherWord{0x20U, 0x11U, 0x22U, 0x33U};
            const TmPorts                   ports = driveTm(block, std::vector<Record>{recordOf(frameWithOcf(otherWord))});
            expect(eq(ports.ocf.size(), 1UZ));
            if (ports.ocf.size() == 1UZ) {
                expect(eq(metaSize(ports.ocf[0], "ccsds_ocf_type"), gr::Size_t{0}));
                expect(!metaHas(ports.ocf[0], "ccsds_clcw_version")) << "none of the eleven CLCW keys is written for a word the CLCW parse refuses";
                expect(!metaHas(ports.ocf[0], "ccsds_clcw_report_value"));
                expect(that % (ports.ocf[0].signal_values == otherWord));
            }
        }
    };

    "a full OCF port holds the whole frame back"_test = [] {
        {
            auto            block  = make<TmFrameDecode>({{"frame_length", gr::Size_t{20}}});
            TmPrimaryHeader first  = tmHeader(0U, 0U, 0U);
            first.ocf_present      = true;
            TmPrimaryHeader second = tmHeader(0U, 1U, 1U);
            second.ocf_present     = true;
            const std::vector<Record> records{recordOf(tmFrame(first, 20UZ)), recordOf(tmFrame(second, 20UZ))};

            std::vector<Record> outBuf(4UZ), shBuf(4UZ), ocfBuf(1UZ); // room on the OCF port for one record only
            InputSpan<Record>   inSpan{std::span<const Record>(records)};
            OutputSpan<Record>  outSpan{std::span<Record>(outBuf)};
            OutputSpan<Record>  shSpan{std::span<Record>(shBuf), 0UZ, nullptr, false};
            OutputSpan<Record>  ocfSpan{std::span<Record>(ocfBuf)};
            std::ignore = block.processBulk(inSpan, outSpan, shSpan, ocfSpan);

            expect(eq(outSpan.count, std::size_t{1})) << "the second frame publishes nothing at all, not even its data field";
            expect(eq(ocfSpan.count, std::size_t{1}));
            expect(eq(inSpan.consumed, std::size_t{1})) << "the held-back frame stays unconsumed";
            expect(eq(block.nFrames, std::uint64_t{1}));
            expect(eq(block.nOcfRecords, std::uint64_t{1}));

            // the same frame presented again, with room this time
            const TmPorts ports = driveTm(block, std::span<const Record>(records).subspan(1UZ));
            expect(eq(ports.out.size(), 1UZ));
            expect(eq(ports.ocf.size(), 1UZ));
            expect(eq(block.nFrames, std::uint64_t{2}));
            expect(eq(block.nDuplicateFrames, std::uint64_t{0})) << "the frame enters the gap state once, on the call that publishes it";
        }
        {
            auto       block    = make<AosFrameDecode>({{"frame_length", gr::Size_t{30}}, {"data_unit", std::string("m_pdu")}, {"has_ocf", true}});
            const auto aosFrame = [](std::uint32_t count) {
                std::vector<std::uint8_t> frame(30UZ, 0U);
                const AosPrimaryHeader    header{.version = 1, .spacecraft_id = 7, .virtual_channel = 3, .vc_frame_count = count, .replay = false, .vc_count_cycle_used = false, .reserved = 0, .vc_count_cycle = 0, .has_fhec = false, .frame_header_error_control = 0};
                std::ignore = put(writeAosPrimaryHeader(header), frame, aosPrimaryHeaderOctets(header.has_fhec));
                return frame;
            };
            const std::vector<Record> records{recordOf(aosFrame(0U)), recordOf(aosFrame(1U))};

            std::vector<Record> outBuf(4UZ), ocfBuf(1UZ);
            InputSpan<Record>   inSpan{std::span<const Record>(records)};
            OutputSpan<Record>  outSpan{std::span<Record>(outBuf)};
            OutputSpan<Record>  ocfSpan{std::span<Record>(ocfBuf)};
            std::ignore = block.processBulk(inSpan, outSpan, ocfSpan);

            expect(eq(outSpan.count, std::size_t{1}));
            expect(eq(inSpan.consumed, std::size_t{1}));
            expect(eq(block.nFrames, std::uint64_t{1}));

            std::vector<Record> outBuf2(4UZ), ocfBuf2(4UZ);
            InputSpan<Record>   inSpan2{std::span<const Record>(records).subspan(1UZ)};
            OutputSpan<Record>  outSpan2{std::span<Record>(outBuf2)};
            OutputSpan<Record>  ocfSpan2{std::span<Record>(ocfBuf2)};
            std::ignore = block.processBulk(inSpan2, outSpan2, ocfSpan2);

            expect(eq(outSpan2.count, std::size_t{1}));
            expect(eq(block.nFrames, std::uint64_t{2}));
            expect(eq(block.nDuplicateFrames, std::uint64_t{0}));
        }
    };

    // ---- the gap values on the record, the counters, and the report cap, at the block ----

    "frame count gaps at the block, and the report cap"_test = [] {
        {
            auto block = make<TmFrameDecode>({{"frame_length", gr::Size_t{20}}});
            // counts 0, 1, 5, 5 on one channel. Three frames are lost across the jump, then one repeats.
            const std::vector<Record> records{recordOf(tmFrame(tmHeader(0U, 0U, 0U), 20UZ)), recordOf(tmFrame(tmHeader(0U, 1U, 1U), 20UZ)), //
                recordOf(tmFrame(tmHeader(0U, 5U, 5U), 20UZ)), recordOf(tmFrame(tmHeader(0U, 6U, 5U), 20UZ))};
            const TmPorts             ports = driveTm(block, records, false, false);

            expect(eq(ports.out.size(), 4UZ));
            expect(!metaHas(ports.out[1], "ccsds_frames_lost")) << "a continuous record carries no gap key";
            expect(eq(metaSize(ports.out[2], "ccsds_frames_lost"), gr::Size_t{3}));
            expect(eq(metaSize(ports.out[2], "ccsds_mc_frames_lost"), gr::Size_t{3}));
            expect(metaString(ports.out[2], "discontinuity").contains("frame_gap"));
            expect(!metaHas(ports.out[3], "ccsds_frames_lost")) << "a repeated count is a duplicate, not a gap";
            expect(eq(block.nFramesLost, std::uint64_t{3}));
            expect(eq(block.nMcFramesLost, std::uint64_t{3}));
            expect(eq(block.nDuplicateFrames, std::uint64_t{1}));
        }
        {
            // the virtual channel's count is continuous while the master channel's jumps. Frames of another
            // virtual channel went missing, and the two separate counters show that.
            auto                      block = make<TmFrameDecode>({{"frame_length", gr::Size_t{20}}});
            const std::vector<Record> records{recordOf(tmFrame(tmHeader(0U, 0U, 0U), 20UZ)), recordOf(tmFrame(tmHeader(0U, 3U, 1U), 20UZ))};
            const TmPorts             ports = driveTm(block, records, false, false);

            expect(eq(ports.out.size(), 2UZ));
            expect(eq(metaSize(ports.out[1], "ccsds_mc_frames_lost"), gr::Size_t{2}));
            expect(eq(metaSize(ports.out[1], "ccsds_frames_lost"), gr::Size_t{0}));
            expect(eq(block.nMcFramesLost, std::uint64_t{2}));
            expect(eq(block.nFramesLost, std::uint64_t{0}));
        }
        {
            // max_frames_lost_report caps the total, not the report. The record still carries the gap it saw.
            auto                      block = make<TmFrameDecode>({{"frame_length", gr::Size_t{20}}, {"max_frames_lost_report", gr::Size_t{2}}});
            const std::vector<Record> records{recordOf(tmFrame(tmHeader(0U, 0U, 0U), 20UZ)), recordOf(tmFrame(tmHeader(0U, 5U, 5U), 20UZ))};
            const TmPorts             ports = driveTm(block, records, false, false);

            expect(eq(ports.out.size(), 2UZ));
            expect(eq(metaSize(ports.out[1], "ccsds_frames_lost"), gr::Size_t{4}));
            expect(metaString(ports.out[1], "discontinuity").contains("frame_gap"));
            expect(eq(block.nFramesLost, std::uint64_t{0})) << "a gap of four past a cap of two is reported and left out of the total";
            expect(eq(block.nMcFramesLost, std::uint64_t{0}));
        }
    };

    "two virtual channels through one decoder keep their own frame counts"_test = [] {
        {
            auto block = make<TmFrameDecode>({{"frame_length", gr::Size_t{20}}});
            // interleaved channels, each continuous in its own count, the master count running across both
            const std::vector<Record> records{recordOf(tmFrame(tmHeader(0U, 0U, 0U), 20UZ)), recordOf(tmFrame(tmHeader(1U, 1U, 100U), 20UZ)), //
                recordOf(tmFrame(tmHeader(0U, 2U, 1U), 20UZ)), recordOf(tmFrame(tmHeader(1U, 3U, 101U), 20UZ))};
            const TmPorts             ports = driveTm(block, records, false, false);

            expect(eq(ports.out.size(), 4UZ));
            expect(eq(block.nFramesLost, std::uint64_t{0})) << "one register per channel, so channel 1's count is no gap in channel 0's";
            expect(eq(block.nDuplicateFrames, std::uint64_t{0}));
            expect(eq(block.nMcFramesLost, std::uint64_t{0}));
            for (const Record& record : ports.out) {
                expect(!metaHas(record, "ccsds_frames_lost"));
            }
        }
        {
            // the same interleave with channel 0 losing three frames. That channel's register sees the gap.
            auto                      block = make<TmFrameDecode>({{"frame_length", gr::Size_t{20}}});
            const std::vector<Record> records{recordOf(tmFrame(tmHeader(0U, 0U, 0U), 20UZ)), recordOf(tmFrame(tmHeader(1U, 1U, 100U), 20UZ)), //
                recordOf(tmFrame(tmHeader(0U, 2U, 4U), 20UZ)), recordOf(tmFrame(tmHeader(1U, 3U, 101U), 20UZ))};
            const TmPorts             ports = driveTm(block, records, false, false);

            expect(eq(ports.out.size(), 4UZ));
            expect(eq(block.nFramesLost, std::uint64_t{3}));
            expect(eq(metaSize(ports.out[2], "ccsds_frames_lost"), gr::Size_t{3}));
            expect(!metaHas(ports.out[3], "ccsds_frames_lost")) << "channel 1 is undisturbed by channel 0's gap";
        }
    };

    // ---- the encoders' counts, fill and refusals ----

    "TmFrameEncode wraps both counts at 256"_test = [] {
        auto block = make<TmFrameEncode>({{"frame_length", gr::Size_t{20}}, {"spacecraft_id", gr::Size_t{42}}, {"virtual_channel", gr::Size_t{1}}});

        std::vector<Record> in;
        for (std::size_t i = 0UZ; i < 258UZ; ++i) {
            in.push_back(recordOf(std::vector<std::uint8_t>(14UZ, 0xA5U))); // 20 - 6 octets, the data field exactly
        }
        const std::vector<Record> frames = drive1(block, in, 300UZ);
        expect(eq(frames.size(), 258UZ));

        const auto headerAt = [&frames](std::size_t index) { return parseTmPrimaryHeader(frames[index].signal_values).value_or(Parsed<TmPrimaryHeader>{}).header; };
        expect(eq(headerAt(0UZ).vc_frame_count, std::uint8_t{0}));
        expect(eq(headerAt(255UZ).vc_frame_count, std::uint8_t{255}));
        expect(eq(headerAt(256UZ).vc_frame_count, std::uint8_t{0})) << "the virtual channel count wraps modulo 256, 4.1.2.6.2";
        expect(eq(headerAt(257UZ).vc_frame_count, std::uint8_t{1}));
        expect(eq(headerAt(0UZ).master_frame_count, std::uint8_t{0}));
        expect(eq(headerAt(255UZ).master_frame_count, std::uint8_t{255}));
        expect(eq(headerAt(256UZ).master_frame_count, std::uint8_t{0})) << "and the master channel count with it, 4.1.2.5.2";
        expect(eq(headerAt(257UZ).master_frame_count, std::uint8_t{1}));
    };

    "AosFrameEncode carries the cycle when the 24-bit count wraps"_test = [] {
        auto block = make<AosFrameEncode>({{"frame_length", gr::Size_t{30}}, {"spacecraft_id", gr::Size_t{7}}, {"virtual_channel", gr::Size_t{3}}, {"data_unit", std::string("m_pdu")}, {"vcfc_cycle_use", true}});
        // 2^24 frames is more than a unit test can emit. The count is seeded one short of the wrap, and the test
        // asserts the two frames on either side of it.
        block._vcCount = kAosCountModulus - 1U;

        const std::vector<Record> frames = drive1(block, std::vector<Record>{recordOf(std::vector<std::uint8_t>(22UZ, 0U)), recordOf(std::vector<std::uint8_t>(22UZ, 0U))});
        expect(eq(frames.size(), 2UZ));

        const auto parsedBefore = parseAosPrimaryHeader(frames[0].signal_values, false);
        const auto parsedAfter  = parseAosPrimaryHeader(frames[1].signal_values, false);
        expect((parsedBefore.has_value() && parsedAfter.has_value()) >> fatal);
        const AosPrimaryHeader& before = parsedBefore->header;
        const AosPrimaryHeader& after  = parsedAfter->header;
        expect(eq(before.vc_frame_count, std::uint32_t{0xFFFFFF}));
        expect(eq(before.vc_count_cycle, std::uint8_t{0}));
        expect(eq(after.vc_frame_count, std::uint32_t{0}));
        expect(eq(after.vc_count_cycle, std::uint8_t{1})) << "the cycle advances on the wrap, 4.1.2.5.5.2";
        expect(frameGap(aosWidenedFrameCount(after), aosWidenedFrameCount(before), aosCountModulus(after)).continuous) << "so the widened counts stay continuous across it";
    };

    "a short data field is padded with the OID fill, which runs on across frames"_test = [] {
        auto block = make<TmFrameEncode>({{"frame_length", gr::Size_t{20}}, {"spacecraft_id", gr::Size_t{42}}, {"virtual_channel", gr::Size_t{1}}});

        const std::vector<Record> in{recordOf(std::vector<std::uint8_t>(4UZ, 0x11U), {{"ccsds_first_header_pointer", gr::Size_t{3}}}), recordOf(std::vector<std::uint8_t>(4UZ, 0x11U))};
        const std::vector<Record> frames = drive1(block, in);
        expect(eq(frames.size(), 2UZ));

        // 6 octets of header and 4 of payload leave ten of fill, which is the standard's own published anchor for the
        // sequence's first ten octets (132.0-B-3 NOTE to 4.1.4.6.2.2)
        const std::vector<std::uint8_t> firstPad(frames[0].signal_values.begin() + 10, frames[0].signal_values.end());
        const std::vector<std::uint8_t> secondPad(frames[1].signal_values.begin() + 10, frames[1].signal_values.end());
        expect(that % (firstPad == std::vector<std::uint8_t>{0xFF, 0xFF, 0xFF, 0xFF, 0x6D, 0xB6, 0xD8, 0x61, 0x45, 0x1F}));
        expect(that % (secondPad != firstPad)) << "the generator carries across frames rather than restarting, 4.1.4.6.2.1";

        const auto first  = parseTmPrimaryHeader(frames[0].signal_values);
        const auto second = parseTmPrimaryHeader(frames[1].signal_values);
        expect((first.has_value() && second.has_value()) >> fatal);
        expect(eq(first->header.first_header_pointer, std::uint16_t{3})) << "the pointer is written as the metadata gave it, the fill notwithstanding";
        expect(eq(second->header.first_header_pointer, kFhpNoPacketStart)) << "a record with no pointer key claims nothing about its zone";
    };

    "the encoders refuse what they cannot write"_test = [] {
        expectRefused(refusedAtSetup<TmFrameEncode>({{"frame_length", gr::Size_t{20}}, {"spacecraft_id", gr::Size_t{1024}}, {"virtual_channel", gr::Size_t{1}}}), "spacecraft_id", "a TM spacecraft identifier past ten bits");
        expectRefused(refusedAtSetup<AosFrameEncode>({{"frame_length", gr::Size_t{30}}, {"spacecraft_id", gr::Size_t{256}}, {"virtual_channel", gr::Size_t{1}}, {"data_unit", std::string("m_pdu")}}), "spacecraft_id", "an AOS spacecraft identifier past eight bits");
        expect(nothrow([] { std::ignore = make<AosFrameEncode>({{"frame_length", gr::Size_t{30}}, {"spacecraft_id", gr::Size_t{255}}, {"virtual_channel", gr::Size_t{1}}, {"data_unit", std::string("m_pdu")}}); })) << "255 is the widest an eight-bit field holds";

        auto                   tm     = make<TmFrameEncode>({{"frame_length", gr::Size_t{20}}, {"spacecraft_id", gr::Size_t{42}}, {"virtual_channel", gr::Size_t{1}}});
        const gr::property_map before = gr::testing::inForce(tm);
        expectRefused(gr::testing::setAndApply(tm, {{"spacecraft_id", gr::Size_t{1024}}}), "spacecraft_id", "a set of a TM spacecraft identifier past ten bits");
        expect(gr::testing::inForce(tm) == before) << "the refused set leaves the settings in force";
        const std::vector<Record> frames = drive1(tm, std::vector<Record>{recordOf(std::vector<std::uint8_t>(14UZ, 0U), {{"ccsds_first_header_pointer", gr::Size_t{5000}}})});
        expect(eq(frames.size(), 1UZ)) << "a pointer key the eleven-bit field cannot hold reads as absent, and the frame is still built";
        expect(eq(tm.nBadPointerKey, std::uint64_t{1}));
        expect(eq(tm.nRefusedHeader, std::uint64_t{0}));
        if (frames.size() == 1UZ) {
            const auto parsed = parseTmPrimaryHeader(frames[0].signal_values);
            expect(parsed.has_value() >> fatal);
            expect(eq(parsed->header.first_header_pointer, kFhpNoPacketStart));
        }

        std::ignore = drive1(tm, std::vector<Record>{recordOf(std::vector<std::uint8_t>(15UZ, 0U))});
        expect(eq(tm.nRefusedOversize, std::uint64_t{1})) << "one octet more than the data field holds";

        auto                      tc    = make<TcFrameEncode>({{"spacecraft_id", gr::Size_t{42}}, {"virtual_channel", gr::Size_t{1}}});
        const std::vector<Record> tcOut = drive1(tc, std::vector<Record>{recordOf(std::vector<std::uint8_t>{}), recordOf(std::vector<std::uint8_t>(3UZ, 0x7EU))});
        expect(eq(tcOut.size(), 1UZ));
        expect(eq(tc.nRefusedEmpty, std::uint64_t{1})) << "4.1.1.1 b) makes the data field mandatory, so an empty payload has no encoding";
        if (tcOut.size() == 1UZ) {
            expect(eq(tcOut[0].signal_values.size(), std::size_t{8}));
        }
    };

    // ---- PacketExtractor kernel: idle, the lost-frame recovery, gaps, split headers, bad pointers, bounds ----
};

int main() { /* not needed for UT */ }
