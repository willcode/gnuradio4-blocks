#include <boost/ut.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <gnuradio-4.0/algorithm/ccsds/TimeCodes.hpp>

/*
 * One instant, 1988-01-18T17:20:43.123456Z, is 569 524 843 123 456 000 ns since the Unix epoch. CCSDS 301.0-B-4 writes
 * the same instant four ways. The first is an ASCII calendar string in either variation. The second is a CDS day 10974
 * with 62 443 123 ms of day and 456 us of millisecond. The third is a CCS calendar code. The fourth is a CUC coarse
 * count of 948 216 043 seconds from the 1958 epoch on the TAI scale. The tests assert every one of those numbers
 * against the same nanosecond value. A code that reads a field one octet too wide fails here, not in a mission.
 *
 * The epoch constant is recomputed from the calendar, not asserted as a literal. 1958 to 1970 is twelve years or 4380
 * days. The leap days of 1960, 1964 and 1968 make it 4383. The two axis bounds are asserted at their exact thresholds.
 * For the 1958 epoch they are 9 602 063 236 coarse seconds and 111 134 days. The value at the bound passes, and its
 * successor is refused. A bound that is only approximately right is wrong on one value.
 *
 * The CUC round trip has an exact boundary, and the boundary is arithmetic. Distinct fraction fields map to distinct
 * nanoseconds only while the least significant bit is at or above one nanosecond. That is 8m <= log2(10^9) = 29.897, or
 * m <= 3. Both halves are asserted. The failure at m = 4 is a measurement, not a warning.
 */
namespace {

using namespace gr::ccsds;

/// The worked instant, computed for this file from the calendar and checked four ways below.
constexpr std::int64_t kWorkedNs = 569'524'843'123'456'000LL;

/// The comparand for a conversion that succeeds.
constexpr std::optional<TimeStatus> kSucceeded = std::nullopt;

/// Stores a conversion's value in `out` and returns its error, or `kSucceeded`. An encoded field is copied to the front of `out`.
template<typename T, typename Out>
std::optional<TimeStatus> into(const std::expected<T, TimeStatus>& result, Out& out) {
    if (!result) {
        return result.error();
    }
    if constexpr (std::is_same_v<T, TField>) {
        std::ranges::copy(result->view(), std::ranges::begin(out));
    } else {
        out = *result;
    }
    return std::nullopt;
}

/// The P-field form: the octets go to the front of `out` and their count to `written`.
std::optional<TimeStatus> into(const std::expected<PField, TimeStatus>& result, std::span<std::uint8_t> out, std::size_t& written) {
    if (!result) {
        return result.error();
    }
    std::ranges::copy(result->view(), out.begin());
    written = result->size;
    return std::nullopt;
}

Layout cucLayout(std::uint8_t coarse, std::uint8_t fine) {
    Layout layout{};
    layout.kind          = TimeCodeKind::cuc;
    layout.coarse_octets = coarse;
    layout.fine_octets   = fine;
    return layout;
}

Layout cdsLayout(std::uint8_t dayOctets, std::uint8_t submilliOctets, bool customEpoch = false) {
    Layout layout{};
    layout.kind            = TimeCodeKind::cds;
    layout.day_octets      = dayOctets;
    layout.submilli_octets = submilliOctets;
    layout.custom_epoch    = customEpoch;
    return layout;
}

Layout ccsLayout(std::uint8_t subsecondOctets, bool dayOfYear = false) {
    Layout layout{};
    layout.kind             = TimeCodeKind::ccs;
    layout.subsecond_octets = subsecondOctets;
    layout.day_of_year      = dayOfYear;
    return layout;
}

/// A CUC T-field with a one-octet coarse count of zero and the given fraction. The result is the fraction's own
/// contribution to the axis alone.
std::int64_t fractionNs(std::uint8_t fine, std::uint64_t fraction, std::uint32_t& subNsPs) {
    std::vector<std::uint8_t> tfield(1UZ + fine, 0U);
    gr::ccsds::detail::writeBigEndian(tfield, 1UZ, fine, fraction);
    Instant instant{};
    boost::ut::expect(into(decode(tfield, cucLayout(1U, fine), 0, 0), instant) == kSucceeded);
    subNsPs = instant.sub_ns_ps;
    return instant.ns + kEpoch1958Ns;
}

/// `fraction -> nanoseconds -> fraction`, through the kernel in both directions.
std::uint64_t roundTripFraction(std::uint8_t fine, std::uint64_t fraction) {
    std::vector<std::uint8_t> tfield(1UZ + fine, 0U);
    gr::ccsds::detail::writeBigEndian(tfield, 1UZ, fine, fraction);
    Instant instant{};
    boost::ut::expect(into(decode(tfield, cucLayout(1U, fine), 0, 0), instant) == kSucceeded);

    std::vector<std::uint8_t> again(1UZ + fine, 0U);
    boost::ut::expect(into(encode(instant, cucLayout(1U, fine), 0, 0), again) == kSucceeded);
    return gr::ccsds::detail::readBigEndian(again, 1UZ, fine);
}

std::string asciiOf(const Instant& instant, TimeCodeKind kind, std::uint8_t digits, bool terminator) {
    const auto code = encodeAscii(instant, kind, digits, terminator);
    boost::ut::expect(code.has_value());
    return code ? std::string{code->view().begin(), code->view().end()} : std::string{};
}

} // namespace

const boost::ut::suite<"ccsds time codes"> timeCodeTests = [] {
    using namespace boost::ut;
    using namespace std::chrono;

    "2. an agency-defined epoch, worked at 1950"_test = [] {
        // The 1958 and 1950 epochs differ by exactly 2922.0 days (301.0-B-4 B3.2), recomputed here.
        const std::int64_t difference = (sys_days{1958y / January / 1} - sys_days{1950y / January / 1}).count();
        expect(eq(difference, std::int64_t{2922}));
        expect(eq((kEpoch1958Days + difference) * 86400, std::int64_t{631'152'000}));

        constexpr std::int64_t        kEpoch1950Ns = -631'152'000LL * 1'000'000'000LL;
        std::array<std::uint8_t, 6UZ> tfield{};
        Instant                       instant{};
        expect(into(decode(tfield, cdsLayout(2U, 0U, true), kEpoch1950Ns, 0), instant) == kSucceeded);
        expect(eq(instant.ns, kEpoch1950Ns)) << "day 0 of a 1950-epoch CDS code is 1950-01-01T00:00:00Z";

        // The same day count against the Level-1 epoch gives 1958. The epoch is therefore read from
        // the layout and not assumed.
        expect(into(decode(tfield, cdsLayout(2U, 0U, false), kEpoch1950Ns, 0), instant) == kSucceeded);
        expect(eq(instant.ns, -kEpoch1958Ns));
    };

    "3. one P-field per code, the T-field length it declares, and its write-back"_test = [] {
        struct Case {
            std::vector<std::uint8_t> pfield;
            TimeCodeKind              kind;
            std::size_t               tFieldOctets;
        };
        // CUC level 1 with 3 coarse and 2 fine octets; CUC extended to 5 and 5; CDS with a 3-octet day and 2
        // submillisecond octets; CCS day of year with 3 subsecond octets.
        const std::array<Case, 4UZ> cases{{{{0x1AU}, TimeCodeKind::cuc, 5UZ}, {{0x9FU, 0x28U}, TimeCodeKind::cuc, 10UZ}, {{0x45U}, TimeCodeKind::cds, 9UZ}, {{0x5BU}, TimeCodeKind::ccs, 10UZ}}};
        for (const Case& c : cases) {
            Layout layout{};
            expect(into(parsePField(c.pfield), layout) == kSucceeded) << static_cast<unsigned>(c.pfield[0]);
            expect(layout.kind == c.kind && eq(layout.p_field_octets, c.pfield.size()) && eq(layout.t_field_octets, c.tFieldOctets)) << static_cast<unsigned>(c.pfield[0]);
            std::array<std::uint8_t, 2UZ> out{};
            std::size_t                   written = 0UZ;
            expect(into(writePField(layout), out, written) == kSucceeded && std::ranges::equal(std::span(out).first(written), c.pfield)) << "the layout writes back the octets it was read from, " << static_cast<unsigned>(c.pfield[0]);
        }
    };

    "5. the CUC round trip, and its exact boundary at m = 3"_test = [] {
        // At m <= 3 the map is injective, and the nearest-rounding inverse recovers every fraction: both ends and two
        // inner values per width.
        for (std::uint8_t m = 1U; m <= 3U; ++m) {
            const std::uint64_t largest = (1ULL << (8U * m)) - 1ULL;
            for (const std::uint64_t f : std::array<std::uint64_t, 4UZ>{0U, 1U, largest / 3U, largest}) {
                expect(eq(roundTripFraction(m, f), f)) << "m " << m << " fraction " << f;
            }
        }

        // The minimum spacing between adjacent fractions at m = 3 is 59 ns, which keeps the map
        // injective at that width and not at the next.
        std::int64_t  minimumStep = kNsPerSecond;
        std::uint32_t discard     = 0U;
        for (std::uint64_t f = 0ULL; f + 1ULL < (1ULL << 24U); f += 9973ULL) {
            const std::int64_t step = fractionNs(3U, f + 1ULL, discard) - fractionNs(3U, f, discard);
            minimumStep             = step < minimumStep ? step : minimumStep;
        }
        expect(eq(minimumStep, std::int64_t{59})) << "2^-24 s is 59.6 ns, so adjacent fractions differ by 59 or 60";

        // At m = 4 distinct fractions share a nanosecond, and no inverse can separate them. Measured.
        std::size_t sharing = 0UZ;
        for (std::uint64_t f = 0ULL; f < 8ULL; ++f) {
            if (fractionNs(4U, f, discard) == 0) {
                ++sharing;
            }
        }
        expect(ge(sharing, 4UZ)) << "at least four distinct fractions map to nanosecond zero: " << sharing;
        expect(neq(roundTripFraction(4U, 3ULL), 3ULL)) << "the round trip cannot be exact at m = 4";

        // The boundary's derivation, as the inequality 8m <= log2(10^9).
        expect(lt(8U * 3U, 30U));
        expect(gt(8U * 4U, 30U));
        expect(gt((1ULL << 30U), 1'000'000'000ULL));
        expect(lt((1ULL << 29U), 1'000'000'000ULL));
    };

    "7. CDS, exact where it is exact and truncating where it is not"_test = [] {
        // A 16-bit submillisecond segment counts microseconds of millisecond, 0 to 999 (Annex A).
        std::array<std::uint8_t, 8UZ> tfield{};
        gr::ccsds::detail::writeBigEndian(tfield, 6UZ, 2UZ, 456ULL);
        Instant instant{};
        expect(into(decode(tfield, cdsLayout(2U, 2U), 0, 0), instant) == kSucceeded);
        expect(eq(instant.ns + kEpoch1958Ns, std::int64_t{456'000}));
        expect(eq(instant.sub_ns_ps, 0U)) << "a microsecond is a thousand nanoseconds and nothing is lost";

        gr::ccsds::detail::writeBigEndian(tfield, 6UZ, 2UZ, 1000ULL);
        expect(into(decode(tfield, cdsLayout(2U, 2U), 0, 0), instant) == TimeStatus::segment_out_of_range) << "0 to 999, not 0 to 65 535";

        // A 32-bit segment counts picoseconds of millisecond, 0 to 999 999 999.
        std::array<std::uint8_t, 10UZ> wide{};
        gr::ccsds::detail::writeBigEndian(wide, 6UZ, 4UZ, 456'789'012ULL);
        expect(into(decode(wide, cdsLayout(2U, 4U), 0, 0), instant) == kSucceeded);
        expect(eq(instant.ns + kEpoch1958Ns, std::int64_t{456'789}));
        expect(eq(instant.sub_ns_ps, 12U)) << "the residue below a nanosecond, returned rather than discarded";

        gr::ccsds::detail::writeBigEndian(wide, 6UZ, 4UZ, 1'000'000'000ULL);
        expect(into(decode(wide, cdsLayout(2U, 4U), 0, 0), instant) == TimeStatus::segment_out_of_range);
        expect(lt(999'999'999ULL, 1ULL << 32U)) << "the reading under which the unit and the width agree";

        // The reserved resolution names no width, so the T-field's length cannot be computed.
        const std::array<std::uint8_t, 1UZ> reserved{0x43U};
        Layout                              layout{};
        expect(into(parsePField(reserved), layout) == TimeStatus::reserved_resolution);

        // The leap millisecond is converted by the same expression, counted and flagged.
        std::array<std::uint8_t, 6UZ> leapField{};
        gr::ccsds::detail::writeBigEndian(leapField, 2UZ, 4UZ, 86'400'123ULL);
        expect(into(decode(leapField, cdsLayout(2U, 0U), 0, 0), instant) == kSucceeded);
        expect(instant.leap) << "23:59:60 has no representation on a POSIX axis, so it is flagged";
        expect(eq(instant.ns + kEpoch1958Ns, std::int64_t{86'400'123} * 1'000'000LL));
        gr::ccsds::detail::writeBigEndian(leapField, 2UZ, 4UZ, 86'401'000ULL);
        expect(into(decode(leapField, cdsLayout(2U, 0U), 0, 0), instant) == TimeStatus::segment_out_of_range) << "past Annex A's widest range";
        gr::ccsds::detail::writeBigEndian(leapField, 2UZ, 4UZ, 86'400'999ULL);
        expect(into(decode(leapField, cdsLayout(2U, 0U), 0, 0), instant) == kSucceeded);
    };

    "8. the worked instant, in four codes and one number"_test = [] {
        // The number itself, from the calendar. 6591 days, then 62 443 seconds into the day.
        const std::int64_t days = (sys_days{1988y / January / 18} - sys_days{1970y / January / 1}).count();
        expect(eq(days, std::int64_t{6591}));
        expect(eq(days * 86400 + 17 * 3600 + 20 * 60 + 43, std::int64_t{569'524'843}));
        expect(eq(569'524'843LL * 1'000'000'000LL + 123'456'000LL, kWorkedNs));

        // ASCII A and B, 301.0-B-4 3.5.1.1's and 3.5.1.2's own examples.
        Instant instant{};
        expect(into(decodeAscii("1988-01-18T17:20:43.123456Z", TimeCodeKind::ascii_a), instant) == kSucceeded);
        expect(eq(instant.ns, kWorkedNs));
        expect(into(decodeAscii("1988-018T17:20:43.123456Z", TimeCodeKind::ascii_b), instant) == kSucceeded);
        expect(eq(instant.ns, kWorkedNs));

        // CDS. Day 10974 from the 1958 epoch, 62 443 123 ms of day and 456 us of millisecond.
        expect(eq(days + kEpoch1958Days, std::int64_t{10974}));
        std::array<std::uint8_t, 8UZ> cds{};
        gr::ccsds::detail::writeBigEndian(cds, 0UZ, 2UZ, 10974ULL);
        gr::ccsds::detail::writeBigEndian(cds, 2UZ, 4UZ, 62'443'123ULL);
        gr::ccsds::detail::writeBigEndian(cds, 6UZ, 2UZ, 456ULL);
        expect(into(decode(cds, cdsLayout(2U, 2U), 0, 0), instant) == kSucceeded);
        expect(eq(instant.ns, kWorkedNs));

        // CCS with three subsecond octets has six decimal places. The subsecond value is 123456 in units of 10^-6 s.
        std::array<std::uint8_t, 10UZ> ccs{0x19U, 0x88U, 0x01U, 0x18U, 0x17U, 0x20U, 0x43U, 0x12U, 0x34U, 0x56U};
        expect(into(decode(ccs, ccsLayout(3U), 0, 0), instant) == kSucceeded);
        expect(eq(instant.ns, kWorkedNs));

        // And the day-of-year variation of the same calendar code: 1988-018.
        std::array<std::uint8_t, 10UZ> ccsDoy{0x19U, 0x88U, 0x00U, 0x18U, 0x17U, 0x20U, 0x43U, 0x12U, 0x34U, 0x56U};
        expect(into(decode(ccsDoy, ccsLayout(3U, true), 0, 0), instant) == kSucceeded);
        expect(eq(instant.ns, kWorkedNs));

        // CUC. A coarse count of 948 216 043 s from the 1958 epoch, on the TAI scale. The TAI-to-UTC relation is
        // asserted as an identity for every offset the test supplies. No table is used.
        expect(eq(569'524'843LL + kEpoch1958Secs, std::int64_t{948'216'043}));
        std::array<std::uint8_t, 6UZ> cuc{};
        gr::ccsds::detail::writeBigEndian(cuc, 0UZ, 4UZ, 948'216'043ULL);
        gr::ccsds::detail::writeBigEndian(cuc, 4UZ, 2UZ, 8'091ULL); // 123 456 us to the nearest 2^-16 s
        for (const std::int32_t k : {0, 1, 10, 27, 37, -5}) {
            expect(into(decode(cuc, cucLayout(4U, 2U), 0, k), instant) == kSucceeded);
            expect(eq(instant.ns, 569'524'843'000'000'000LL - std::int64_t{k} * 1'000'000'000LL + 123'458'862LL)) << "offset " << k;
            expect(instant.tai == (k == 0)) << "the scale is named, never assumed";
        }

        // The four codes and the ASCII encoder agree in the other direction too.
        instant    = Instant{};
        instant.ns = kWorkedNs;
        expect(eq(asciiOf(instant, TimeCodeKind::ascii_a, 6U, true), std::string{"1988-01-18T17:20:43.123456Z"}));
        expect(eq(asciiOf(instant, TimeCodeKind::ascii_b, 6U, true), std::string{"1988-018T17:20:43.123456Z"}));

        std::array<std::uint8_t, 8UZ> cdsBack{};
        expect(into(encode(instant, cdsLayout(2U, 2U), 0, 0), cdsBack) == kSucceeded);
        expect(cdsBack == cds);

        std::array<std::uint8_t, 10UZ> ccsBack{};
        expect(into(encode(instant, ccsLayout(3U), 0, 0), ccsBack) == kSucceeded);
        expect(ccsBack == ccs);
    };

    "9. CCS binary coded decimal, its ranges, and its resolution boundary"_test = [] {
        // Every subsecond octet count. k <= 4 is exact on the axis, and k >= 5 truncates.
        for (std::uint8_t k = 0U; k <= 6U; ++k) {
            const Layout              layout = ccsLayout(k);
            std::vector<std::uint8_t> tfield(timeFieldOctets(layout));
            Instant                   source{};
            source.ns        = kWorkedNs;
            source.sub_ns_ps = 789U;
            expect(into(encode(source, layout, 0, 0), tfield) == kSucceeded);
            Instant back{};
            expect(into(decode(tfield, layout, 0, 0), back) == kSucceeded);

            const std::int64_t resolution = k <= 4U ? gr::ccsds::detail::powerOfTen(9U - 2U * k) : 1;
            expect(eq(back.ns, (kWorkedNs / resolution) * resolution)) << "k " << static_cast<unsigned>(k);
            if (k == 4U) {
                expect(eq(resolution, std::int64_t{10})) << "10^-8 s is 10 ns, still above a nanosecond";
            }
            if (k >= 5U) {
                expect(eq(back.ns, kWorkedNs)) << "exact on the axis, with the residue below it carried separately";
            }
        }
        expect(eq(gr::ccsds::detail::powerOfTen(1U), std::int64_t{10}));

        // A nibble above 9 is refused at every one of the thirteen octet positions.
        const Layout                   layout = ccsLayout(6U);
        std::array<std::uint8_t, 13UZ> base{0x19U, 0x88U, 0x01U, 0x18U, 0x17U, 0x20U, 0x43U, 0x12U, 0x34U, 0x56U, 0x00U, 0x00U, 0x00U};
        Instant                        instant{};
        expect(into(decode(base, layout, 0, 0), instant) == kSucceeded);
        for (std::size_t i = 0UZ; i < base.size(); ++i) {
            std::array<std::uint8_t, 13UZ> bad = base;
            bad[i]                             = static_cast<std::uint8_t>(bad[i] | 0x0AU);
            expect(into(decode(bad, layout, 0, 0), instant) == TimeStatus::bad_bcd) << "position " << i;
        }

        // Annex A's ranges, each at its boundary and one past it.
        struct Row {
            std::array<std::uint8_t, 7UZ> field;
            bool                          admitted;
            const char*                   what;
        };
        const std::array<Row, 14UZ> rows{
            Row{{0x19U, 0x88U, 0x12U, 0x01U, 0x00U, 0x00U, 0x00U}, true, "month 12"},                //
            Row{{0x19U, 0x88U, 0x13U, 0x01U, 0x00U, 0x00U, 0x00U}, false, "month 13"},               //
            Row{{0x19U, 0x88U, 0x01U, 0x31U, 0x00U, 0x00U, 0x00U}, true, "31 January"},              //
            Row{{0x19U, 0x88U, 0x01U, 0x32U, 0x00U, 0x00U, 0x00U}, false, "32 January"},             //
            Row{{0x19U, 0x88U, 0x04U, 0x30U, 0x00U, 0x00U, 0x00U}, true, "30 April"},                //
            Row{{0x19U, 0x88U, 0x04U, 0x31U, 0x00U, 0x00U, 0x00U}, false, "31 April"},               //
            Row{{0x20U, 0x00U, 0x02U, 0x29U, 0x00U, 0x00U, 0x00U}, true, "29 February 2000"},        //
            Row{{0x20U, 0x00U, 0x02U, 0x30U, 0x00U, 0x00U, 0x00U}, false, "30 February 2000"},       //
            Row{{0x19U, 0x00U, 0x02U, 0x28U, 0x00U, 0x00U, 0x00U}, true, "28 February 1900"},        //
            Row{{0x19U, 0x00U, 0x02U, 0x29U, 0x00U, 0x00U, 0x00U}, false, "29 February 1900"},       //
            Row{{0x19U, 0x88U, 0x01U, 0x01U, 0x23U, 0x00U, 0x00U}, true, "hour 23"},                 //
            Row{{0x19U, 0x88U, 0x01U, 0x01U, 0x24U, 0x00U, 0x00U}, false, "hour 24"},                //
            Row{{0x19U, 0x88U, 0x01U, 0x01U, 0x00U, 0x00U, 0x60U}, true, "second 60, the leap one"}, //
            Row{{0x19U, 0x88U, 0x01U, 0x01U, 0x00U, 0x00U, 0x61U}, false, "second 61"},              //
        };
        for (const Row& row : rows) {
            const std::optional<TimeStatus> status = into(decode(row.field, ccsLayout(0U), 0, 0), instant);
            expect((status == kSucceeded) == row.admitted) << row.what;
        }
        // The century rule, both ways, is the standard library's and not a hand-written one.
        expect(year{2000}.is_leap());
        expect(!year{1900}.is_leap());

        // The day-of-year variation's ranges.
        const std::array<std::uint8_t, 7UZ> leapDoy{0x19U, 0x88U, 0x03U, 0x66U, 0x00U, 0x00U, 0x00U};
        expect(into(decode(leapDoy, ccsLayout(0U, true), 0, 0), instant) == kSucceeded) << "day 366 of a leap year";
        const std::array<std::uint8_t, 7UZ> pastLeapDoy{0x19U, 0x88U, 0x03U, 0x67U, 0x00U, 0x00U, 0x00U};
        expect(into(decode(pastLeapDoy, ccsLayout(0U, true), 0, 0), instant) == TimeStatus::segment_out_of_range);
        const std::array<std::uint8_t, 7UZ> commonDoy{0x19U, 0x89U, 0x03U, 0x65U, 0x00U, 0x00U, 0x00U};
        expect(into(decode(commonDoy, ccsLayout(0U, true), 0, 0), instant) == kSucceeded) << "day 365 of a common year";
        const std::array<std::uint8_t, 7UZ> pastCommonDoy{0x19U, 0x89U, 0x03U, 0x66U, 0x00U, 0x00U, 0x00U};
        expect(into(decode(pastCommonDoy, ccsLayout(0U, true), 0, 0), instant) == TimeStatus::segment_out_of_range);
    };

    "10. the ASCII grammar, its subsets, and its fraction"_test = [] {
        expect(eq(std::string_view{"1988-01-18T17:20:43"}.size(), 19UZ)) << "form A's base length, counted";
        expect(eq(std::string_view{"1988-018T17:20:43"}.size(), 17UZ)) << "form B's";

        Instant instant{};
        expect(into(decodeAscii("1988-01-18T17:20:43", TimeCodeKind::ascii_a), instant) == kSucceeded) << "the terminator is optional";
        expect(eq(instant.ns, 569'524'843'000'000'000LL));
        expect(into(decodeAscii("1988-01-18T17:20:43Z", TimeCodeKind::ascii_a), instant) == kSucceeded);
        expect(eq(instant.ns, 569'524'843'000'000'000LL));

        // Right truncation. The omitted subfields take their zero values.
        expect(into(decodeAscii("1988-01-18", TimeCodeKind::ascii_a), instant) == kSucceeded);
        expect(eq(instant.ns, 6591LL * 86400LL * 1'000'000'000LL)) << "that day's midnight";
        expect(into(decodeAscii("1988-01-18T17:20", TimeCodeKind::ascii_a), instant) == kSucceeded);
        expect(eq(instant.ns, (6591LL * 86400LL + 17 * 3600 + 20 * 60) * 1'000'000'000LL));

        // Left truncation and a time-only subset name no instant at all.
        expect(into(decodeAscii("17:20:43", TimeCodeKind::ascii_a), instant) == TimeStatus::incomplete_calendar);
        expect(into(decodeAscii("-01-18T17:20:43", TimeCodeKind::ascii_a), instant) == TimeStatus::incomplete_calendar);
        expect(into(decodeAscii("Z", TimeCodeKind::ascii_a), instant) == TimeStatus::incomplete_calendar);

        // Rule (d): a subset may not be a partial subfield.
        expect(into(decodeAscii("1988-1-18T17:20:43", TimeCodeKind::ascii_a), instant) == TimeStatus::bad_character);
        expect(into(decodeAscii("1988-01-18X17:20:43", TimeCodeKind::ascii_a), instant) == TimeStatus::bad_character);

        // The fraction is an integer parse. Of fifteen digits it keeps nine, then three, and counts the rest.
        expect(into(decodeAscii("1988-01-18T17:20:43.123456789012345", TimeCodeKind::ascii_a), instant) == kSucceeded);
        expect(eq(instant.ns, 569'524'843'123'456'789LL));
        expect(eq(instant.sub_ns_ps, 12U));
        expect(eq(static_cast<unsigned>(instant.precision_discarded_digits), 3U));

        expect(into(decodeAscii("1988-01-18T17:20:43.999999999999", TimeCodeKind::ascii_a), instant) == kSucceeded);
        expect(eq(instant.ns, 569'524'843'999'999'999LL)) << "which a double path does not reliably produce";
        expect(eq(instant.sub_ns_ps, 999U));

        // A short fraction pads on the right, as a decimal fraction requires.
        expect(into(decodeAscii("1988-01-18T17:20:43.5", TimeCodeKind::ascii_a), instant) == kSucceeded);
        expect(eq(instant.ns, 569'524'843'500'000'000LL));
        expect(into(decodeAscii("1988-01-18T17:20:43.", TimeCodeKind::ascii_a), instant) == TimeStatus::bad_character);
    };

    "11. one purpose-built input per status, and the two bounds at their exact thresholds"_test = [] {
        Instant instant{};
        Layout  layout{};

        // short_field, both directions.
        const std::array<std::uint8_t, 3UZ> truncated{};
        expect(into(decode(truncated, cucLayout(4U, 2U), 0, 0), instant) == TimeStatus::short_field);
        expect(into(parsePField(std::span<const std::uint8_t>{}), layout) == TimeStatus::short_field);

        // bad_p_field: a second octet that declares a third.
        const std::array<std::uint8_t, 2UZ> thirdOctet{0x9FU, 0x80U};
        expect(into(parsePField(thirdOctet), layout) == TimeStatus::bad_p_field);

        // reserved_code, and no_epoch_defined with its declared length read beside it.
        for (const unsigned code : {0U, 3U, 7U}) {
            const std::array<std::uint8_t, 1UZ> pfield{static_cast<std::uint8_t>(code << 4U)};
            expect(into(parsePField(pfield), layout) == TimeStatus::reserved_code) << "identification " << code;
        }
        const std::array<std::uint8_t, 1UZ> agency{0x6FU};
        expect(into(parsePField(agency), layout) == TimeStatus::no_epoch_defined);
        expect(eq(agencyTimeFieldOctets(agency[0]), 16UZ)) << "so a caller can skip the field and keep its place";

        // reserved_resolution, both codes.
        const std::array<std::uint8_t, 1UZ> cdsReserved{0x43U};
        expect(into(parsePField(cdsReserved), layout) == TimeStatus::reserved_resolution);
        const std::array<std::uint8_t, 1UZ> ccsReserved{0x57U};
        expect(into(parsePField(ccsReserved), layout) == TimeStatus::reserved_resolution);

        // bad_bcd, bad_character, incomplete_calendar.
        const std::array<std::uint8_t, 7UZ> badNibble{0x1AU, 0x88U, 0x01U, 0x18U, 0x00U, 0x00U, 0x00U};
        expect(into(decode(badNibble, ccsLayout(0U), 0, 0), instant) == TimeStatus::bad_bcd);
        expect(into(decodeAscii("1988/01/18T17:20:43", TimeCodeKind::ascii_a), instant) == TimeStatus::bad_character);
        expect(into(decodeAscii("01-18T17:20:43", TimeCodeKind::ascii_a), instant) == TimeStatus::incomplete_calendar) << "a form with no year names no instant";

        // segment_out_of_range.
        const std::array<std::uint8_t, 7UZ> month13{0x19U, 0x88U, 0x13U, 0x01U, 0x00U, 0x00U, 0x00U};
        expect(into(decode(month13, ccsLayout(0U), 0, 0), instant) == TimeStatus::segment_out_of_range);

        // axis_overflow: the CUC bound, at the threshold and one past it.
        expect(eq(maxCoarseSeconds(-kEpoch1958Ns), 9'602'063'236ULL)) << "(2^63 - 1)/10^9 + 378 691 200";
        std::array<std::uint8_t, 5UZ> coarse{};
        gr::ccsds::detail::writeBigEndian(coarse, 0UZ, 5UZ, 9'602'063'236ULL);
        expect(into(decode(coarse, cucLayout(5U, 0U), 0, 0), instant) == kSucceeded);
        gr::ccsds::detail::writeBigEndian(coarse, 0UZ, 5UZ, 9'602'063'237ULL);
        expect(into(decode(coarse, cucLayout(5U, 0U), 0, 0), instant) == TimeStatus::axis_overflow);
        gr::ccsds::detail::writeBigEndian(coarse, 0UZ, 5UZ, (1ULL << 40U) - 1ULL);
        expect(into(decode(coarse, cucLayout(5U, 0U), 0, 0), instant) == TimeStatus::axis_overflow);
        // A four-octet coarse count cannot fail the test. The check exists at five octets for that reason.
        expect(lt(std::uint64_t{0xFFFFFFFFULL}, maxCoarseSeconds(-kEpoch1958Ns)));

        // axis_overflow: the CDS day bound, likewise.
        expect(eq(maxDayCount(-kEpoch1958Ns), 111'134ULL)) << "106 751 + 4383";
        std::array<std::uint8_t, 7UZ> day{};
        gr::ccsds::detail::writeBigEndian(day, 0UZ, 3UZ, 111'134ULL);
        expect(into(decode(day, cdsLayout(3U, 0U), 0, 0), instant) == kSucceeded);
        gr::ccsds::detail::writeBigEndian(day, 0UZ, 3UZ, 111'135ULL);
        expect(into(decode(day, cdsLayout(3U, 0U), 0, 0), instant) == TimeStatus::axis_overflow);
        expect(eq(kMaxAxisSeconds / 86400, std::int64_t{106'751}));

        // bad_p_field and segment_out_of_range on the ASCII codes, which have no P-field and at most nine digits.
        const auto asciiPField = writePField(Layout{.kind = TimeCodeKind::ascii_a});
        expect(!asciiPField.has_value() && asciiPField.error() == TimeStatus::bad_p_field) << "the ASCII codes have no P-field";
        const auto asciiTField = encode(Instant{}, Layout{.kind = TimeCodeKind::ascii_b}, 0, 0);
        expect(!asciiTField.has_value() && asciiTField.error() == TimeStatus::bad_p_field);
        const auto tooManyDigits = encodeAscii(Instant{}, TimeCodeKind::ascii_a, 10U, true);
        expect(!tooManyDigits.has_value() && tooManyDigits.error() == TimeStatus::segment_out_of_range);
    };

    "a CUC fraction field wider than the conversion carries"_test = [] {
        // The conversion uses four fractional octets, so a wider field holds the value in its top four
        // and zero below them. Writing it into the whole field would need a shift as wide as the field.
        Instant source{};
        source.ns = -kEpoch1958Ns + 123'456'789LL;
        for (const std::uint8_t fine : {std::uint8_t{4U}, std::uint8_t{5U}, std::uint8_t{9U}, std::uint8_t{10U}}) {
            const Layout              layout = cucLayout(1U, fine);
            std::vector<std::uint8_t> tfield(timeFieldOctets(layout));
            expect(into(encode(source, layout, 0, 0), tfield) == kSucceeded) << "fine " << static_cast<unsigned>(fine);
            expect(gt(gr::ccsds::detail::readBigEndian(tfield, 1UZ, 4UZ), 0ULL)) << "the value is in the top four octets";
            for (std::size_t i = 5UZ; i < tfield.size(); ++i) {
                expect(eq(static_cast<unsigned>(tfield[i]), 0U)) << "fine " << static_cast<unsigned>(fine) << " octet " << i;
            }
            Instant back{};
            expect(into(decode(tfield, layout, 0, 0), back) == kSucceeded);
            const std::int64_t difference = back.ns > source.ns ? back.ns - source.ns : source.ns - back.ns;
            expect(le(difference, std::int64_t{1})) << "fine " << static_cast<unsigned>(fine) << " difference " << difference;
        }
    };
};

int main() { /* tests are automatically registered and run */ }
