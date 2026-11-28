#ifndef GNURADIO_CCSDS_FIELD_ROUTER_HPP
#define GNURADIO_CCSDS_FIELD_ROUTER_HPP

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <gnuradio-4.0/Block.hpp>
#include <gnuradio-4.0/BlockRegistry.hpp>
#include <gnuradio-4.0/DataSet.hpp>
#include <gnuradio-4.0/Port.hpp>
#include <gnuradio-4.0/annotated.hpp>

#include <gnuradio-4.0/ccsds/RecordHelpers.hpp>

/**
 * @brief `FieldRouter` routes a record by a CCSDS field that the decoder has written to metadata.
 *
 * One block serves two profiles, `"apid"` and `"virtual_channel"`. It has N output ports plus `other`, not one port
 * with a metadata filter. The ports are a `std::vector<PortOut<T, Async>>`. The routing is visible in the flowgraph.
 * The block reads the field once, and the branch is a port assignment. It evaluates no predicate per candidate. The
 * port set is fixed.
 */
namespace gr::blocks::ccsds {

GR_REGISTER_BLOCK(gr::blocks::ccsds::FieldRouter)

/*!
@brief Routes a `DataSet<std::uint8_t>` by `ccsds_apid` or `ccsds_vcid`, one output port per named value.

A record whose value equals `values[i]` goes to `outputs[i]`. Any other record goes to `other`. A record whose key is
absent or holds a type other than `gr::Size_t` is counted in `nMissingKey`. Any other unmatched record is counted in
`nOther`. A value of the wrong type reads as absent. A record that has crossed a network can carry anything under a key,
and the block assigns it no guessed value. With `other` unconnected, the block drops an unmatched record and still
counts it.

`n_outputs` sets the number of output ports, and `values` holds one value per port. The block refuses a `field` other
than the two profiles under `field`, and under `values` one that is empty, holds another number of entries than
`n_outputs`, repeats a value or holds a value wider than the field. A user changes `n_outputs` and `values` in one call.
*/
struct FieldRouter : Block<FieldRouter> {
    using Description = Doc<"Routes a CCSDS record by APID or virtual channel identifier, one output port per named value plus an `other` catch-all">;

    PortIn<DataSet<std::uint8_t>, Async>               in;
    std::vector<PortOut<DataSet<std::uint8_t>, Async>> outputs{};
    PortOut<DataSet<std::uint8_t>, Async, Optional>    other;

    struct Settings {
        Annotated<gr::Size_t, Doc<"output ports, one per entry of values">, Visible, Limits<Min<1U>, Max<2048U>>, PortCountFor<"outputs">> n_outputs = 1U;
        Annotated<std::string, Doc<"required field, 'apid' (ccsds_apid) or 'virtual_channel' (ccsds_vcid)">, Visible>                      field{};
        Annotated<std::vector<gr::Size_t>, Doc<"required field value of each output port, in port order">, Visible>                        values{};

        GR_MAKE_REFLECTABLE(Settings, n_outputs, field, values);
    } settings;

    GR_MAKE_REFLECTABLE(FieldRouter, in, outputs, other, settings);

    std::vector<std::uint64_t> nRouted{};
    std::uint64_t              nOther      = 0ULL;
    std::uint64_t              nMissingKey = 0ULL;

    const char*               _key = "ccsds_apid";
    std::vector<std::int32_t> _valueToPort{}; // indexed by field value, -1 for no matching output port

    [[nodiscard]] static constexpr gr::Size_t maxValueOf(std::string_view field) noexcept { return field == "apid" ? 2047U : 63U; }

    std::optional<gr::Refused> checkSettings(const Settings& s) const {
        if (s.field.value.empty()) {
            return gr::Refused(s.field, "required: 'apid' or 'virtual_channel'");
        }
        if (s.field.value != "apid" && s.field.value != "virtual_channel") {
            return gr::Refused(s.field, std::format("not one of: apid, virtual_channel: '{}'", s.field.value));
        }
        const std::vector<gr::Size_t>& values = s.values.value;
        if (values.empty()) {
            return gr::Refused(s.values, "required: an empty routing table names no output");
        }
        if (values.size() != s.n_outputs.value) {
            return gr::Refused(s.values, std::format("not one entry per output of the {} outputs: {}", s.n_outputs.value, values.size()));
        }
        const gr::Size_t maxValue = maxValueOf(s.field.value);
        for (std::size_t i = 0UZ; i < values.size(); ++i) {
            if (values[i] > maxValue) {
                return gr::Refused(s.values, std::format("entry {} out of range [0, {}] of {}: {}", i, maxValue, s.field.value, values[i]));
            }
            for (std::size_t j = 0UZ; j < i; ++j) {
                if (values[i] == values[j]) {
                    return gr::Refused(s.values, std::format("entries {} and {} repeat a value: {}", j, i, values[i]));
                }
            }
        }
        return std::nullopt;
    }

    // the check holds `values` to one entry per output, so the table and the ports change together
    void applySettings(const Settings& s) {
        if (s.n_outputs.changed()) {
            outputs.resize(static_cast<std::size_t>(s.n_outputs.value));
        }
        _key = s.field.value == "apid" ? "ccsds_apid" : "ccsds_vcid";
        nRouted.assign(s.values.value.size(), 0ULL);
        _valueToPort.assign(std::size_t{maxValueOf(s.field.value)} + 1UZ, -1);
        for (std::size_t i = 0UZ; i < s.values.value.size(); ++i) {
            _valueToPort[s.values.value[i]] = static_cast<std::int32_t>(i);
        }
    }

    void stop() {
        std::string report;
        const auto  append = [&report](std::string_view label, std::uint64_t count) {
            if (count > 0ULL) {
                std::format_to(std::back_inserter(report), "{}{}: {}", report.empty() ? "" : ", ", label, count);
            }
        };
        for (std::size_t i = 0UZ; i < nRouted.size(); ++i) {
            append(std::format("outputs[{}]", i), nRouted[i]);
        }
        append("other", nOther);
        append("missing key", nMissingKey);
        if (!report.empty()) {
            std::println(stderr, "gr::blocks::ccsds::FieldRouter '{}': {}", this->name, report);
        }
    }

    template<gr::OutputSpanLike TOutSpan>
    [[nodiscard]] work::Status processBulk(InputSpanLike auto& inSpan, std::span<TOutSpan>& outs, OutputSpanLike auto& otherSpan) {
        const bool               otherConnected = otherSpan.isConnected;
        std::vector<std::size_t> madePerPort(outs.size(), 0UZ);
        std::size_t              madeOther = 0UZ;
        std::size_t              consumed  = 0UZ;

        while (consumed < inSpan.size()) {
            const DataSet<std::uint8_t>&    record = inSpan[consumed];
            const std::optional<gr::Size_t> value  = detail::readSize(detail::metaOf(record), _key);

            std::optional<std::size_t> portIndex;
            const bool                 missingKey = !value.has_value();
            if (!missingKey && *value < _valueToPort.size() && _valueToPort[*value] >= 0) {
                portIndex = static_cast<std::size_t>(_valueToPort[*value]);
            }

            // The room test comes before every count. A record held back for lack of room is counted once, on the call
            // that routes it.
            if (portIndex.has_value()) {
                if (madePerPort[*portIndex] >= outs[*portIndex].size()) {
                    break; // no room on this record's port, retry next call
                }
                outs[*portIndex][madePerPort[*portIndex]] = record;
                ++madePerPort[*portIndex];
                ++nRouted[*portIndex];
            } else {
                if (otherConnected) {
                    if (madeOther >= otherSpan.size()) {
                        break;
                    }
                    otherSpan[madeOther] = record;
                    ++madeOther;
                }
                if (missingKey) {
                    ++nMissingKey;
                } else {
                    ++nOther;
                }
            }
            ++consumed;
        }

        std::ignore = inSpan.consume(consumed);
        for (std::size_t i = 0UZ; i < outs.size(); ++i) {
            outs[i].publish(madePerPort[i]);
        }
        otherSpan.publish(otherConnected ? madeOther : 0UZ);

        if (consumed == 0UZ) {
            const bool anyRoom = otherSpan.size() > 0UZ || std::ranges::any_of(outs, [](const auto& outSpan) { return outSpan.size() > 0UZ; });
            return anyRoom ? work::Status::INSUFFICIENT_INPUT_ITEMS : work::Status::INSUFFICIENT_OUTPUT_ITEMS;
        }
        return work::Status::OK;
    }
};

} // namespace gr::blocks::ccsds

#endif // GNURADIO_CCSDS_FIELD_ROUTER_HPP
