#ifndef GNURADIO_BASIC_RECORD_MERGE_HPP
#define GNURADIO_BASIC_RECORD_MERGE_HPP

#include <algorithm>
#include <complex>
#include <cstddef>
#include <ranges>
#include <span>
#include <type_traits>
#include <vector>

#include <gnuradio-4.0/Block.hpp>
#include <gnuradio-4.0/BlockRegistry.hpp>
#include <gnuradio-4.0/DataSet.hpp>
#include <gnuradio-4.0/Port.hpp>
#include <gnuradio-4.0/annotated.hpp>
#include <gnuradio-4.0/meta/utils.hpp>

namespace gr::blocks::basic {

GR_REGISTER_BLOCK(gr::blocks::basic::RecordMerge, [T], [ uint8_t, int16_t, int32_t, float, std::complex<float> ])

template<typename T>
requires(std::is_arithmetic_v<T> || gr::meta::complex_like<T>)
struct RecordMerge : Block<RecordMerge<T>, NoTagPropagation> {
    using Description = Doc<R""(
@brief Joins the records of `n_inputs` record streams into one, in port order, without dropping or reordering any.

A decoder chain can end in several record streams that form one stream of events. Examples are the frames that
passed a check, the frames that failed it, and the records a framer refused. Each stage states its own outcome on its
own port. An asynchronous output that nobody reads fills its edge and stops the block that writes it. Every failure
port therefore needs a reader, and this block is one.

**Nothing is dropped.** A record is consumed only in the call that publishes it. A full output span delays the
record to a later call. **Nothing is reordered within an input.** One input's records reach `out` in the order they
arrived. Across inputs the order is the port order within one call. The input buffers share no clock. Each record
states its own time in its own metadata.

Each input's records are counted in `n_records`, in port order. `n_inputs` changes only while the graph is stopped, and never removes a connected input. An unconnected input is neither an error nor a
stall. It offers nothing. The asynchronous ports let the block run on the inputs that have records.
)"">;

    std::vector<PortIn<DataSet<T>, Async>> inputs;
    PortOut<DataSet<T>, Async>             out;

    struct Settings {
        Annotated<gr::Size_t, Visible, Doc<"number of record inputs">, Limits<Min<1U>, Max<32U>>, PortCountFor<"inputs">> n_inputs = 1U;

        GR_MAKE_REFLECTABLE(Settings, n_inputs);
    } settings;

    struct Status {
        Annotated<std::vector<gr::Size_t>, Doc<"records taken from each input in port order">> n_records{};

        GR_MAKE_REFLECTABLE(Status, n_records);
    } status;

    GR_MAKE_REFLECTABLE(RecordMerge, inputs, out, settings, status);

    void reset() { std::ranges::fill(status.n_records.value, gr::Size_t{0U}); }

    void applySettings(const Settings& s) {
        if (s.n_inputs.changed()) {
            inputs.resize(s.n_inputs);
            status.n_records.value.resize(s.n_inputs, gr::Size_t{0U});
        }
    }

    template<gr::InputSpanLike TInSpan>
    [[nodiscard]] work::Status processBulk(std::span<TInSpan>& ins, OutputSpanLike auto& outSpan) {
        const std::size_t room      = outSpan.isConnected ? outSpan.size() : 0UZ;
        std::size_t       published = 0UZ;

        for (std::size_t port = 0UZ; port < ins.size(); ++port) {
            TInSpan&          inSpan = ins[port];
            const std::size_t take   = std::min(inSpan.size(), room - published);
            for (std::size_t k = 0UZ; k < take; ++k) {
                outSpan[published + k] = inSpan[k]; // copied and not moved, because the record belongs to the input buffer
            }
            // a tag at input relative index r annotates record r, and record r of this input leaves at this offset
            for (const auto& [relIndex, tagMap] : inSpan.tags()) {
                if (relIndex >= 0 && relIndex < static_cast<std::ptrdiff_t>(take)) {
                    outSpan.publishTag(tagMap.get(), published + static_cast<std::size_t>(relIndex));
                }
            }
            std::ignore = inSpan.consume(take);
            if (port < status.n_records.value.size()) {
                status.n_records.value[port] += static_cast<gr::Size_t>(take);
            }
            published += take;
        }

        outSpan.publish(published);
        if (published == 0UZ) {
            const bool anyOffered = std::ranges::any_of(ins, [](const TInSpan& in) { return in.size() > 0UZ; });
            return anyOffered ? work::Status::INSUFFICIENT_OUTPUT_ITEMS : work::Status::INSUFFICIENT_INPUT_ITEMS;
        }
        return work::Status::OK;
    }
};

} // namespace gr::blocks::basic

#endif // GNURADIO_BASIC_RECORD_MERGE_HPP
