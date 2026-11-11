#include <boost/ut.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <complex>
#include <cstdint>
#include <cstring>
#include <expected>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <gnuradio-4.0/Tag.hpp>
#include <gnuradio-4.0/Value.hpp>
#include <gnuradio-4.0/YamlPmt.hpp>

#include <gnuradio-4.0/algorithm/network/PacketEnvelope.hpp>

// The envelope is a byte format. The assertions below check bytes wherever a peer would see bytes. They cover one fully
// specified message derived by hand and every refusal a header alone can express. They also check the item-type table
// against the framework enumeration it borrows at compile time. Nothing here opens a socket. The format is testable
// with its transport switched off.

namespace {

using namespace gr::network;

constexpr std::array<std::uint8_t, 32> kGoldenHeader{0x47U, 0x52U, 0x34U, 0x50U, 0x01U, 0x00U, 0x00U, 0x20U, //
    0x06U, 0x00U, 0x01U, 0x01U, 0x05U, 0x00U, 0x00U, 0x00U,                                                  //
    0x05U, 0x00U, 0x00U, 0x00U, 0x58U, 0x00U, 0x00U, 0x00U,                                                  //
    0x00U, 0x00U, 0x00U, 0x00U, 0x45U, 0xD6U, 0xE3U, 0xBAU};

constexpr std::string_view kGoldenMetadata = "\ncrc_ok: !!bool true\nprotocol:  \"ax25\"\nsample_start: !!uint64 4096\nsequence: !!uint64 7\n";

[[nodiscard]] EnvelopeHeader goldenHeaderFields() {
    EnvelopeHeader header;
    header.item_type     = 6U; // UInt8
    header.item_size     = 1U;
    header.item_count    = 5U;
    header.payload_bytes = 5U;
    header.meta_bytes    = static_cast<std::uint32_t>(kGoldenMetadata.size());
    return header;
}

/// @brief A header whose CRC is recomputed after @p corrupt has edited the covered bytes.
///
/// The test then reaches the field-value refusal before the CRC can catch the edit.
template<typename F>
[[nodiscard]] std::array<std::uint8_t, 32> resealed(F&& corrupt) {
    std::array<std::uint8_t, 32> bytes = kGoldenHeader;
    corrupt(bytes);
    const std::uint32_t crc = static_cast<std::uint32_t>(kHeaderCrc.compute(std::span<const std::uint8_t>(bytes.data(), 28UZ)));
    bytes[28UZ]             = static_cast<std::uint8_t>(crc & 0xFFU);
    bytes[29UZ]             = static_cast<std::uint8_t>((crc >> 8U) & 0xFFU);
    bytes[30UZ]             = static_cast<std::uint8_t>((crc >> 16U) & 0xFFU);
    bytes[31UZ]             = static_cast<std::uint8_t>((crc >> 24U) & 0xFFU);
    return bytes;
}

[[nodiscard]] EnvelopeError refusalOf(std::span<const std::uint8_t> bytes) {
    const auto decoded = decodeHeader(bytes);
    boost::ut::expect(!decoded.has_value()) << "a corrupted header was accepted";
    return decoded.has_value() ? EnvelopeError::BadMagic : decoded.error();
}

/// @brief Encode one packet's three described frames, the way a transport sink would.
template<typename T>
struct Message {
    std::array<std::uint8_t, 32> header{};
    std::string                  metadata{};
    std::vector<std::uint8_t>    payload{};
};

template<typename T>
[[nodiscard]] Message<T> encodeMessage(std::span<const T> items, const gr::property_map& map) {
    Message<T> message;
    message.metadata = gr::pmt::yaml::serialize(map);
    const auto raw   = std::as_bytes(items);
    message.payload.resize(raw.size());
    std::memcpy(message.payload.data(), raw.data(), raw.size());

    EnvelopeHeader header;
    header.item_type     = kItemTypeCode<T>;
    header.item_size     = static_cast<std::uint8_t>(sizeof(T));
    header.item_count    = static_cast<std::uint32_t>(items.size());
    header.payload_bytes = static_cast<std::uint32_t>(raw.size());
    header.meta_bytes    = static_cast<std::uint32_t>(message.metadata.size());
    message.header       = encodeHeader(header);
    return message;
}

/// @brief Decode the three frames back into items and a map, as a transport source would.
template<typename T>
[[nodiscard]] std::pair<std::vector<T>, gr::property_map> decodeMessage(const Message<T>& message) {
    const auto header = decodeHeader(message.header);
    boost::ut::expect(header.has_value()) << "a self-encoded header was refused";
    if (!header.has_value()) {
        return {};
    }
    boost::ut::expect(header->payload_bytes == message.payload.size());
    boost::ut::expect(header->meta_bytes == message.metadata.size());

    std::vector<T> items(header->item_count);
    if (!items.empty()) {
        std::memcpy(items.data(), message.payload.data(), message.payload.size());
    }
    gr::property_map map;
    if (header->meta_bytes != 0U) { // the empty map short-circuits, and the reader does not call deserialize("")
        const auto parsed = gr::pmt::yaml::deserialize(message.metadata);
        boost::ut::expect(parsed.has_value()) << "the metadata frame did not parse";
        if (parsed.has_value()) {
            map = *parsed;
        }
    }
    return {std::move(items), std::move(map)};
}

template<typename T>
void roundTripType(std::string_view label) {
    using namespace boost::ut;
    for (const std::size_t nItems : {1UZ, 2UZ, 1500UZ}) {
        std::vector<T> items(nItems);
        for (std::size_t i = 0UZ; i < nItems; ++i) {
            if constexpr (gr::meta::complex_like<T>) {
                items[i] = T(static_cast<typename T::value_type>(i + 1UZ), static_cast<typename T::value_type>(-static_cast<double>(i + 1UZ)));
            } else {
                items[i] = static_cast<T>(i + 1UZ);
            }
        }
        gr::property_map map;
        map.insert_or_assign(gr::property_map::key_type("sequence"), gr::pmt::Value(static_cast<std::uint64_t>(nItems)));
        map.insert_or_assign(gr::property_map::key_type("protocol"), gr::pmt::Value(std::string(label)));

        const Message<T> message   = encodeMessage(std::span<const T>(items), map);
        const auto [back, backMap] = decodeMessage(message);
        expect(eq(back.size(), items.size())) << label << " item count";
        expect(std::ranges::equal(back, items)) << label << " payload bytes";
        expect(backMap == map) << label << " metadata map";
    }
}

} // namespace

const boost::ut::suite<"packet envelope"> envelopeTests = [] {
    using namespace boost::ut;

    "the golden header, byte for byte"_test = [] {
        const std::array<std::uint8_t, 32> encoded = encodeHeader(goldenHeaderFields());
        expect(std::ranges::equal(encoded, kGoldenHeader)) << "encodeHeader did not reproduce the specified 32 bytes";

        const auto decoded = decodeHeader(kGoldenHeader);
        expect(decoded.has_value()) << "the specified header was refused";
        if (decoded.has_value()) {
            expect(eq(decoded->wire_version, std::uint16_t{1U}));
            expect(eq(decoded->byte_order, std::uint8_t{0U}));
            expect(eq(decoded->header_bytes, std::uint8_t{32U}));
            expect(eq(decoded->item_type, std::uint16_t{6U}));
            expect(eq(decoded->item_size, std::uint8_t{1U}));
            expect(eq(decoded->meta_encoding, std::uint8_t{1U}));
            expect(eq(decoded->item_count, std::uint32_t{5U}));
            expect(eq(decoded->payload_bytes, std::uint32_t{5U}));
            expect(eq(decoded->meta_bytes, std::uint32_t{88U}));
            expect(eq(decoded->flags, std::uint32_t{0U}));
            expect(eq(decoded->header_crc, std::uint32_t{0xBAE3D645U}));
        }

        // the catalog check value confirms the parameter set, and the residue gives a reader a one-line validation
        const std::string_view check = "123456789";
        expect(eq(static_cast<std::uint32_t>(kHeaderCrc.compute(std::span<const std::uint8_t>(reinterpret_cast<const std::uint8_t*>(check.data()), check.size()))), std::uint32_t{0xCBF43926U}));
        expect(eq(static_cast<std::uint32_t>(kHeaderCrc.compute(kGoldenHeader)), kHeaderCrcResidue));
    };

    "the item-type table"_test = [] {
        struct Legal {
            std::uint16_t code;
            std::uint8_t  size;
        };
        constexpr std::array<Legal, 12> legal{{{2U, 1U}, {3U, 2U}, {4U, 4U}, {5U, 8U}, {6U, 1U}, {7U, 2U}, {8U, 4U}, {9U, 8U}, {10U, 4U}, {11U, 8U}, {12U, 8U}, {13U, 16U}}};
        for (const auto& [code, size] : legal) {
            const std::optional<std::uint8_t> got = itemSizeOf(code);
            expect(got.has_value()) << "item type" << code << "should be legal";
            if (got.has_value()) {
                expect(eq(*got, size)) << "item type" << code << "size";
            }
        }
        for (const std::uint16_t refused : {std::uint16_t{0U}, std::uint16_t{1U}, std::uint16_t{14U}, std::uint16_t{15U}, std::uint16_t{16U}, std::uint16_t{256U}}) {
            expect(!itemSizeOf(refused).has_value()) << "item type" << refused << "should be refused";
        }
        // five registered sample types inside twelve legal codes inside sixteen enumerators
        expect(eq(legal.size(), 12UZ));
        expect(eq(static_cast<std::size_t>(kLastItemTypeCode - kFirstItemTypeCode + 1U), 12UZ));
    };

    // Every refusal a header alone can express, over a 32-byte span and no more, so nothing can have been sized from
    // a field before it was checked.
    "every kernel refusal"_test = [] {
        expect(refusalOf(resealed([](auto& b) { b[0UZ] = 0x67U; })) == EnvelopeError::BadMagic);
        expect(refusalOf(resealed([](auto& b) { b[4UZ] = 0U; })) == EnvelopeError::BadVersion);
        expect(refusalOf(resealed([](auto& b) { b[4UZ] = 2U; })) == EnvelopeError::FutureVersion);
        expect(refusalOf(resealed([](auto& b) { b[5UZ] = 1U; })) == EnvelopeError::FutureVersion); // 0x0100 = 256
        expect(refusalOf(resealed([](auto& b) { b[6UZ] = 1U; })) == EnvelopeError::ByteOrder);
        expect(refusalOf(resealed([](auto& b) { b[7UZ] = 31U; })) == EnvelopeError::BadHeaderBytes);
        expect(refusalOf(resealed([](auto& b) { b[7UZ] = 33U; })) == EnvelopeError::BadHeaderBytes);
        for (const std::uint16_t code : {std::uint16_t{0U}, std::uint16_t{1U}, std::uint16_t{14U}, std::uint16_t{15U}, std::uint16_t{16U}}) {
            expect(refusalOf(resealed([code](auto& b) {
                b[8UZ] = static_cast<std::uint8_t>(code & 0xFFU);
                b[9UZ] = static_cast<std::uint8_t>(code >> 8U);
            })) == EnvelopeError::UnsupportedItemType)
                << "item type" << code;
        }
        expect(refusalOf(resealed([](auto& b) { b[10UZ] = 2U; })) == EnvelopeError::BadItemSize);
        expect(refusalOf(resealed([](auto& b) { b[16UZ] = 6U; })) == EnvelopeError::PayloadLengthField);
        expect(refusalOf(resealed([](auto& b) { b[11UZ] = 2U; })) == EnvelopeError::UnknownMetaEncoding);
        expect(refusalOf(resealed([](auto& b) { b[24UZ] = 1U; })) == EnvelopeError::UnknownFlags) << "flags bit 0";
        expect(refusalOf(std::span<const std::uint8_t>(kGoldenHeader.data(), 31UZ)) == EnvelopeError::BadHeaderBytes);

        // Bytes [8, 28) carry no field a reader consults before the CRC, so a flipped bit in them is caught by the CRC
        // alone, as is one in the check value's own bytes. Bytes [0, 8) are the four fields that locate the CRC and
        // are named above.
        for (const std::size_t bit : {100UZ, 8UZ * 28UZ + 5UZ}) {
            std::array<std::uint8_t, 32> bytes = kGoldenHeader;
            bytes[bit / 8UZ] ^= static_cast<std::uint8_t>(1U << (bit % 8UZ));
            expect(refusalOf(bytes) == EnvelopeError::BadHeaderCrc) << "flipped bit" << bit << "was not caught by the CRC";
        }
    };

    "round trip over every registered type"_test = [] {
        roundTripType<std::uint8_t>("uint8");
        roundTripType<std::int16_t>("int16");
        roundTripType<std::int32_t>("int32");
        roundTripType<float>("float32");
        roundTripType<std::complex<float>>("complex32");
    };

    "complex items are real then imaginary"_test = [] {
        const std::vector<std::complex<float>> items{{1.f, -2.f}};
        const Message<std::complex<float>>     message = encodeMessage(std::span<const std::complex<float>>(items), gr::property_map{});
        expect(eq(message.payload.size(), 8UZ));
        std::array<std::uint8_t, 8> expected{};
        const float                 re = 1.f;
        const float                 im = -2.f;
        std::memcpy(expected.data(), &re, 4UZ);
        std::memcpy(expected.data() + 4UZ, &im, 4UZ);
        expect(std::ranges::equal(message.payload, expected)) << "interleaved order is not real then imaginary";

        const auto header = decodeHeader(message.header);
        expect(header.has_value());
        if (header.has_value()) {
            expect(eq(header->item_type, std::uint16_t{12U}));
            expect(eq(header->item_size, std::uint8_t{8U}));
        }
    };

    "the empty map and the empty payload"_test = [] {
        // meta_bytes == 0 is the empty map. A reader short-circuits it and does not ask deserialize what an empty
        // document means.
        expect(eq(gr::pmt::yaml::serialize(gr::property_map{}).size(), 0UZ));

        const std::vector<std::uint8_t> none{};
        const Message<std::uint8_t>     message = encodeMessage(std::span<const std::uint8_t>(none), gr::property_map{});
        expect(eq(message.metadata.size(), 0UZ));
        expect(eq(message.payload.size(), 0UZ));

        const auto header = decodeHeader(message.header);
        expect(header.has_value()) << "an empty payload is a stated empty payload, not a refusal";
        if (header.has_value()) {
            expect(eq(header->item_count, std::uint32_t{0U}));
            expect(eq(header->payload_bytes, std::uint32_t{0U}));
            expect(eq(header->meta_bytes, std::uint32_t{0U}));
        }
        const auto [back, backMap] = decodeMessage(message);
        expect(back.empty());
        expect(backMap.empty());
    };
};

int main() { /* not needed for UT */ }
