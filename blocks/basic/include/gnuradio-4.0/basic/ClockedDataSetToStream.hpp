#ifndef GNURADIO_CLOCKEDDATASETTOSTREAM_HPP
#define GNURADIO_CLOCKEDDATASETTOSTREAM_HPP

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <deque>
#include <format>
#include <iterator>
#include <limits>
#include <print>
#include <string>
#include <string_view>
#include <vector>

#include <gnuradio-4.0/Block.hpp>
#include <gnuradio-4.0/BlockRegistry.hpp>
#include <gnuradio-4.0/DataSet.hpp>
#include <gnuradio-4.0/Port.hpp>
#include <gnuradio-4.0/annotated.hpp>

namespace gr::blocks::basic {

GR_REGISTER_BLOCK(gr::blocks::basic::ClockedDataSetToStream, [T], [float])

/*!
@brief Plays `DataSet<T>` records into a continuous stream of `T`, paced by a clock input.

Each record's samples appear at the record's stated position. Every other position holds
`T{}`. `DataSetToStream` concatenates records and reports the gaps between them. This block
fills the gaps. A live sink needs a continuous stream in which idle time is explicit. After
the last record the idle time has no bound. Record positions alone cannot tell the block when
to stop. The pace comes from a second input, a clock stream. The block consumes clock items
and does not read their values. For every `input_chunk_size` clock items consumed, it
publishes `output_chunk_size` output samples. These are the framework's runtime resampling
settings. The defaults 3 and 5 turn 4800 clock items into 8000 output samples, a voice rate
from a symbol rate. Output cannot run ahead of the clock. A real-time clock branch gives a
real-time output. A file-rate run of the same graph gives the same sample sequence faster.

A record's first sample goes to the output position in `meta_information[0]["sample_start"]`.
An absent key means position 0. The position is on the output stream's clock, and the block
does not translate it. A record with no samples or no metadata map is skipped and counted. A
record wholly behind the emitted position is dropped, and its length is counted in
`n_late_samples`. A partly late record plays its remainder, and the overlap is counted.
Each output position takes its sample from the earliest-arrived queued record that covers it.
Overlapping records resolve in arrival order. A record placed behind a queued later-positioned
record plays. The sample sequence depends only on the records and their positions. The
schedule changes it only by delivering a record late, and `n_late_samples` counts that case.

The queue has two bounds. A record that starts more than `max_lead` samples ahead of the
emitted position is dropped. A record that arrives while `max_records` records wait is dropped,
and a partly late record dropped this way adds nothing to `n_late_samples`. `n_records_dropped`
counts both cases. A lowered `max_records` drops the newest queued records beyond it, counted in
`n_records_dropped`. The queue's size and its reach ahead stay bounded whatever
arrives. The default `max_records` of 1024 holds about 20 seconds of 20 ms frames. The default
`max_lead` of 28,800,000 samples is ten minutes at 48 kHz.

`stop()` prints the nonzero counts of late samples, unplaced records and dropped records once.
*/
template<typename T>
struct ClockedDataSetToStream : Block<ClockedDataSetToStream<T>, Resampling<3UZ, 5UZ, false>> {
    using Description = Doc<"Plays records into a continuous stream at their stated positions, paced by a clock input. The idle value fills every other position. The output advances at a fixed ratio to the clock.">;

    PortIn<std::uint8_t>      clock; //!< consumed for pace, values not read
    PortIn<DataSet<T>, Async> in;
    PortOut<T>                out;

    struct Settings {
        Annotated<gr::Size_t, Doc<"most records queued at once">, Limits<Min<1U>>, Visible>        max_records = 1024U;
        Annotated<gr::Size_t, Unit<"samples">, Doc<"furthest accepted start ahead of the output">> max_lead    = 28'800'000U;

        GR_MAKE_REFLECTABLE(Settings, max_records, max_lead);
    } settings;

    struct Status {
        Annotated<std::uint64_t, Doc<"clock items consumed">>                         clock_items        = 0U;
        Annotated<std::uint64_t, Doc<"output samples published">>                     samples_emitted    = 0U;
        Annotated<std::uint64_t, Doc<"record samples the clock had passed">>          n_late_samples     = 0U;
        Annotated<std::uint64_t, Doc<"unplaced records">>                             n_records_unplaced = 0U;
        Annotated<std::uint64_t, Doc<"records dropped past max_lead or max_records">> n_records_dropped  = 0U;

        GR_MAKE_REFLECTABLE(Status, clock_items, samples_emitted, n_late_samples, n_records_unplaced, n_records_dropped);
    } status;

    GR_MAKE_REFLECTABLE(ClockedDataSetToStream, clock, in, out, settings, status);

    //! A queued record's samples with the output positions they cover, [start, end).
    struct Queued {
        std::uint64_t  start = 0ULL;
        std::uint64_t  end   = 0ULL;
        std::vector<T> values{};
    };

    std::deque<Queued> _pending{};
    std::uint64_t      _emitted   = 0ULL;
    std::uint64_t      _idleUntil = 0ULL; //!< no queued record covers a position before this one

    void applySettings(const Settings& s) {
        if (!s.max_records.changed()) {
            return;
        }
        while (_pending.size() > static_cast<std::size_t>(s.max_records.value)) {
            _pending.pop_back();
            ++status.n_records_dropped.value;
        }
    }

    void stop() {
        std::string report;
        const auto  append = [&report](std::string_view label, std::uint64_t count) {
            if (count > 0ULL) {
                std::format_to(std::back_inserter(report), "{}{}: {}", report.empty() ? "" : ", ", label, count);
            }
        };
        append("late samples", status.n_late_samples.value);
        append("unplaced records", status.n_records_unplaced.value);
        append("dropped records", status.n_records_dropped.value);
        if (!report.empty()) {
            std::println(stderr, "gr::blocks::basic::ClockedDataSetToStream '{}': {}", this->name, report);
        }
    }

    //! Queues one record at its stated position, or counts it as unplaced, late or dropped.
    //! `processBulk` calls it for each arriving record.
    void absorb(const DataSet<T>& record) {
        if (record.signal_values.empty() || record.meta_information.empty()) {
            ++status.n_records_unplaced.value;
            return;
        }
        std::uint64_t start = 0ULL;
        const auto&   map   = record.meta_information[0UZ];
        if (const auto entry = map.find(property_map::key_type("sample_start")); entry != map.end()) {
            start = entry->second.value_or(std::uint64_t{0ULL});
        }
        if (start > _emitted && start - _emitted > static_cast<std::uint64_t>(settings.max_lead.value)) {
            ++status.n_records_dropped.value;
            return;
        }
        const std::uint64_t end = start + record.signal_values.size();
        if (end <= _emitted) {
            // wholly behind the emitted position
            status.n_late_samples.value += record.signal_values.size();
            return;
        }
        if (_pending.size() >= static_cast<std::size_t>(settings.max_records.value)) {
            ++status.n_records_dropped.value;
            return;
        }
        if (start < _emitted) {
            // the part behind the emitted position
            status.n_late_samples.value += _emitted - start;
        }
        _pending.push_back(Queued{.start = start, .end = end, .values = record.signal_values});
        _idleUntil = std::min(_idleUntil, start);
    }

    [[nodiscard]] work::Status processBulk(InputSpanLike auto& clockSpan, InputSpanLike auto& inSpan, OutputSpanLike auto& outSpan) {
        for (const auto& record : inSpan) {
            absorb(record);
        }
        std::ignore = inSpan.consume(inSpan.size());

        const std::size_t icz    = static_cast<std::size_t>(this->input_chunk_size);
        const std::size_t ocz    = static_cast<std::size_t>(this->output_chunk_size);
        const std::size_t chunks = std::min(clockSpan.size() / icz, outSpan.size() / ocz);
        const std::size_t made   = chunks * ocz;
        for (std::size_t i = 0UZ; i < made; ++i) {
            outSpan[i] = popSample();
        }
        std::ignore = clockSpan.consume(chunks * icz);
        outSpan.publish(made);

        status.clock_items.value += chunks * icz;
        status.samples_emitted.value = _emitted;
        if (made == 0UZ && inSpan.size() == 0UZ) {
            return outSpan.size() < ocz ? work::Status::INSUFFICIENT_OUTPUT_ITEMS : work::Status::INSUFFICIENT_INPUT_ITEMS;
        }
        return work::Status::OK;
    }

private:
    //! The sample at the stream position now leaving, from the earliest-arrived record that
    //! covers it or from the idle value between records.
    //! A queued record wholly behind the emitted position leaves the queue when the search
    //! reaches it. Positions before `_idleUntil` take the idle value without a search.
    [[nodiscard]] T popSample() {
        T value{};
        if (_emitted >= _idleUntil) {
            std::uint64_t nextStart = std::numeric_limits<std::uint64_t>::max();
            bool          covered   = false;
            for (auto it = _pending.begin(); it != _pending.end();) {
                if (it->end <= _emitted) {
                    it = _pending.erase(it);
                    continue;
                }
                if (_emitted >= it->start) {
                    value   = it->values[static_cast<std::size_t>(_emitted - it->start)];
                    covered = true;
                    break;
                }
                nextStart = std::min(nextStart, it->start);
                ++it;
            }
            if (!covered) {
                _idleUntil = nextStart;
            }
        }
        ++_emitted;
        return value;
    }
};

} // namespace gr::blocks::basic

#endif // GNURADIO_CLOCKEDDATASETTOSTREAM_HPP
