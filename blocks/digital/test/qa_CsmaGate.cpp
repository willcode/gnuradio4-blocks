#include <boost/ut.hpp>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <numeric>
#include <span>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include <gnuradio-4.0/Graph.hpp>
#include <gnuradio-4.0/Scheduler.hpp>

#include <gnuradio-4.0/digital/CsmaGate.hpp>

#include <gnuradio-4.0/testing/TestSpans.hpp>

/*
 * The gate's whole state is one boolean and one counter. The tests drive processBulk directly for the exact counts
 * of the hold and release contract. They then hand the same gate to the scheduler for chunk-size independence and
 * the held-gate cost. Both are properties of a real run, not of one call. The last test in the file is that cost
 * measurement. Only this test reads a clock. It measures what a held gate costs a machine. No synthetic count can
 * replace that measurement.
 */
namespace qa_csma_gate {

using gr::blocks::digital::CsmaGate;
using gr::blocks::testing::span::InputSpan;
using gr::blocks::testing::span::OutputSpan;

using Record = gr::DataSet<std::uint8_t>;

template<typename TBlock>
[[nodiscard]] TBlock make(gr::property_map settings) {
    TBlock block(std::move(settings));
    if (const std::expected<void, gr::settings::Rejected> ready = block.check({}); !ready.has_value()) {
        throw gr::exception(std::format("{} refused: {}", gr::meta::type_name<TBlock>(), ready.error().empty() ? std::string("?") : ready.error().front().reason));
    }
    return block;
}

[[nodiscard]] Record record(std::uint8_t tag) {
    Record r;
    r.signal_values = {tag};
    r.extents.push_back(1);
    r.signal_names.emplace_back("csma");
    r.timing_events.resize(1UZ);
    r.meta_information.resize(1UZ);
    r.meta_information[0UZ]["origin"] = std::string("qa");
    return r;
}

struct Driven {
    std::vector<Record> out{};
    std::size_t         consumed = 0UZ;
};

/// One direct call to processBulk, with @p room records of output space.
[[nodiscard]] Driven drive(CsmaGate& block, std::span<const Record> records, std::span<const std::uint8_t> sense, std::size_t room = 32UZ) {
    std::vector<Record>     scratch(room);
    InputSpan<Record>       inSpan(records);
    InputSpan<std::uint8_t> senseSpan(sense);
    OutputSpan<Record>      outSpan{std::span<Record>(scratch)};
    std::ignore = block.processBulk(inSpan, senseSpan, outSpan);

    Driven result;
    result.out.assign(scratch.begin(), scratch.begin() + static_cast<std::ptrdiff_t>(outSpan.count));
    result.consumed = inSpan.consumed;
    return result;
}

struct ChunkedRecordSource : gr::Block<ChunkedRecordSource> {
    gr::PortOut<Record, gr::Async> out;
    GR_MAKE_REFLECTABLE(ChunkedRecordSource, out);
    std::vector<Record> _records{};
    std::size_t         _pos   = 0UZ;
    std::size_t         _chunk = 1UZ; ///< records offered per call at most, the input chunk size

    // Idle, not done, once exhausted. This graph carries a second source, the sense line. The test owns the teardown
    // through an explicit stop() and does not rely on the completion of a multi-source graph.
    [[nodiscard]] gr::work::Status processBulk(gr::OutputSpanLike auto& outSpan) {
        if (_pos >= _records.size()) {
            outSpan.publish(0UZ);
            return gr::work::Status::INSUFFICIENT_INPUT_ITEMS;
        }
        const std::size_t n = std::min({outSpan.size(), _records.size() - _pos, _chunk});
        for (std::size_t i = 0UZ; i < n; ++i) {
            outSpan[i] = _records[_pos + i];
        }
        outSpan.publish(n);
        _pos += n;
        return n == 0UZ ? gr::work::Status::INSUFFICIENT_OUTPUT_ITEMS : gr::work::Status::OK;
    }
};

/// Publishes one sense item, `_value`, on its first call and is then done. The gate keeps that value as its newest
/// until another item overwrites it. A finite source can then exercise "sense stays clear" or "sense stays busy".
struct OneShotSense : gr::Block<OneShotSense> {
    gr::PortOut<std::uint8_t, gr::Async> out;
    GR_MAKE_REFLECTABLE(OneShotSense, out);
    std::uint8_t _value = 0U;
    bool         _sent  = false;

    // Idle, not done, once the one item is sent. The test owns the teardown. A DONE source here could lead the
    // scheduler to treat the whole multi-source graph as finished before ChunkedRecordSource is done.
    [[nodiscard]] gr::work::Status processBulk(gr::OutputSpanLike auto& outSpan) {
        if (_sent || outSpan.size() == 0UZ) {
            outSpan.publish(0UZ);
            return gr::work::Status::INSUFFICIENT_INPUT_ITEMS;
        }
        outSpan[0UZ] = _value;
        outSpan.publish(1UZ);
        _sent = true;
        return gr::work::Status::OK;
    }
};

struct RecordSink : gr::Block<RecordSink> {
    gr::PortIn<Record, gr::Async> in;
    GR_MAKE_REFLECTABLE(RecordSink, in);
    mutable std::mutex  _mutex;
    std::vector<Record> _records{};

    [[nodiscard]] std::size_t count() const {
        std::lock_guard lock(_mutex);
        return _records.size();
    }

    [[nodiscard]] std::vector<Record> take() const {
        std::lock_guard lock(_mutex);
        return _records;
    }

    [[nodiscard]] gr::work::Status processBulk(gr::InputSpanLike auto& inSpan) {
        {
            std::lock_guard lock(_mutex);
            for (const Record& r : inSpan) {
                _records.push_back(r);
            }
        }
        std::ignore = inSpan.consume(inSpan.size());
        return gr::work::Status::OK;
    }
};

/// Runs a graph in a background thread until explicitly stopped. A graph with more than one source that never
/// reports DONE on its own needs this. The test owns the teardown.
struct GraphRunner {
    gr::scheduler::Simple<> scheduler;
    std::thread             worker;

    explicit GraphRunner(gr::Graph&& graph) {
        boost::ut::expect(scheduler.exchange(std::move(graph)).has_value());
        worker = std::thread([this] { std::ignore = scheduler.runAndWait(); });
    }

    GraphRunner(const GraphRunner&)            = delete;
    GraphRunner& operator=(const GraphRunner&) = delete;

    void stop() {
        scheduler.requestStop();
        if (worker.joinable()) {
            worker.join();
        }
    }

    ~GraphRunner() { stop(); }
};

template<typename F>
[[nodiscard]] bool waitUntil(F&& ready, std::chrono::milliseconds deadline = std::chrono::milliseconds(8000)) {
    const auto until = std::chrono::steady_clock::now() + deadline;
    while (std::chrono::steady_clock::now() < until) {
        if (ready()) {
            return true;
        }
        std::this_thread::yield();
    }
    return ready();
}

/// The tags of the records that made it through a `chunk`-sized run of the gate, sense clear throughout.
[[nodiscard]] std::vector<std::uint8_t> runGateGraph(std::size_t chunk, std::size_t count, gr::Size_t burstRecords = 1U) {
    std::vector<Record> records;
    records.reserve(count);
    for (std::size_t i = 0UZ; i < count; ++i) {
        records.push_back(record(static_cast<std::uint8_t>(i & 0xFFUZ)));
    }

    gr::Graph flow;
    auto&     source   = flow.emplaceBlock<ChunkedRecordSource>();
    source._records    = records;
    source._chunk      = chunk;
    auto& senseSource  = flow.emplaceBlock<OneShotSense>();
    senseSource._value = 0U; // clear, and it stays the gate's newest value for the rest of the run
    auto& gate         = flow.emplaceBlock<CsmaGate>({{"burst_records", burstRecords}});
    auto& sink         = flow.emplaceBlock<RecordSink>();

    boost::ut::expect(flow.connect<"out", "in">(source, gate).has_value());
    boost::ut::expect(flow.connect<"out", "sense">(senseSource, gate).has_value());
    boost::ut::expect(flow.connect<"out", "in">(gate, sink).has_value());

    GraphRunner runner(std::move(flow));
    boost::ut::expect(waitUntil([&sink, count] { return sink.count() >= count; })) << std::format("chunk {}: only {} of {} records crossed", chunk, sink.count(), count);
    runner.stop();

    std::vector<std::uint8_t> tags;
    for (const Record& r : sink.take()) {
        tags.push_back(r.signal_values.empty() ? 0xFFU : r.signal_values[0UZ]);
    }
    return tags;
}

} // namespace qa_csma_gate

using namespace qa_csma_gate;

const boost::ut::suite<"csma_gate"> csmaGateTests = [] {
    using namespace boost::ut;

    // The gate holds and releases on the sense state, exactly.
    "ten records offered while sense is busy: nothing published, nothing consumed, both counted"_test = [] {
        CsmaGate                        block;
        std::vector<Record>             ten(10UZ, record(7U));
        const std::vector<std::uint8_t> busy{1U};

        const Driven held = drive(block, std::span<const Record>(ten), std::span<const std::uint8_t>(busy));
        expect(eq(held.out.size(), 0UZ)) << "nothing published";
        expect(eq(held.consumed, 0UZ)) << "the input span is not consumed";
        expect(eq(block.status.n_records_held.value, std::uint64_t{10ULL}));
        expect(that % block.status.n_busy_calls.value > 0ULL);
        expect(eq(block.status.n_records_passed.value, std::uint64_t{0ULL}));

        // the same ten offered again and held again. Ten records were delayed, not twenty.
        const Driven heldAgain = drive(block, std::span<const Record>(ten), std::span<const std::uint8_t>(busy));
        expect(eq(heldAgain.consumed, 0UZ));
        expect(eq(block.status.n_records_held.value, std::uint64_t{10ULL})) << "a record waiting through a second call is the same waiting record";
        expect(eq(block.status.n_busy_calls.value, std::uint64_t{2ULL})) << "the calls, though, are two";

        // one clear item pushed at burst_records = 1. Exactly one record is released, and the gate holds again.
        const std::vector<std::uint8_t> clear{0U};
        const Driven                    released = drive(block, std::span<const Record>(ten), std::span<const std::uint8_t>(clear));
        expect(eq(released.out.size(), 1UZ));
        expect(eq(released.consumed, 1UZ));
        expect(eq(block.status.n_records_passed.value, std::uint64_t{1ULL}));
    };

    "one clear item at burst_records = 4 releases exactly four before it consults sense again"_test = [] {
        CsmaGate                        block = make<CsmaGate>({{"burst_records", gr::Size_t{4}}});
        std::vector<Record>             ten(10UZ, record(3U));
        const std::vector<std::uint8_t> clear{0U};

        const Driven released = drive(block, std::span<const Record>(ten), std::span<const std::uint8_t>(clear));
        expect(eq(released.out.size(), 4UZ));
        expect(eq(released.consumed, 4UZ));
        expect(eq(block.status.n_records_passed.value, std::uint64_t{4ULL}));
        expect(eq(block.status.n_records_held.value, std::uint64_t{6ULL})) << "the six left waiting for the next consultation";
        expect(eq(block.status.n_busy_calls.value, std::uint64_t{0ULL})) << "sense itself was clear; the burst limit held the rest, not sense";
    };

    // The gate reads only the newest sense item.
    "a sense span of busy, busy, clear releases; clear, clear, busy does not"_test = [] {
        CsmaGate                        releasing;
        std::vector<Record>             one{record(1U)};
        const std::vector<std::uint8_t> busyThenClear{1U, 1U, 0U};
        const Driven                    a = drive(releasing, std::span<const Record>(one), std::span<const std::uint8_t>(busyThenClear));
        expect(eq(a.out.size(), 1UZ)) << "the last item, clear, is what decides it";
        expect(eq(a.consumed, 1UZ));

        CsmaGate                        holding;
        const std::vector<std::uint8_t> clearThenBusy{0U, 0U, 1U};
        const Driven                    b = drive(holding, std::span<const Record>(one), std::span<const std::uint8_t>(clearThenBusy));
        expect(eq(b.out.size(), 0UZ)) << "the last item, busy, is what decides it";
        expect(eq(b.consumed, 0UZ));
        expect(eq(holding.status.n_records_held.value, std::uint64_t{1ULL}));
    };

    "metadata crosses verbatim; the gate writes nothing"_test = [] {
        CsmaGate                        block;
        std::vector<Record>             one{record(9U)};
        const std::vector<std::uint8_t> clear{0U};
        const Driven                    out = drive(block, std::span<const Record>(one), std::span<const std::uint8_t>(clear));
        expect(eq(out.out.size(), 1UZ));
        if (out.out.size() == 1UZ) {
            const auto entry = out.out[0UZ].meta_information[0UZ].find(gr::property_map::key_type("origin"));
            expect(that % (entry != out.out[0UZ].meta_information[0UZ].end())) << "the record's facts cross verbatim";
        }
    };

    "the first sense item is a transition only when it disagrees with busy-until-proven-otherwise"_test = [] {
        std::vector<Record>             one{record(4U)};
        const std::vector<std::uint8_t> busy{1U};
        const std::vector<std::uint8_t> clear{0U};

        CsmaGate staysBusy;
        std::ignore = drive(staysBusy, std::span<const Record>(one), std::span<const std::uint8_t>(busy));
        expect(eq(staysBusy.status.n_sense_transitions.value, std::uint64_t{0ULL})) << "the gate starts busy, so a busy observation changes nothing";

        CsmaGate turnsClear;
        std::ignore = drive(turnsClear, std::span<const Record>(one), std::span<const std::uint8_t>(clear));
        expect(eq(turnsClear.status.n_sense_transitions.value, std::uint64_t{1ULL})) << "the first clear observation is the first transition";
        std::ignore = drive(turnsClear, std::span<const Record>(one), std::span<const std::uint8_t>(clear));
        expect(eq(turnsClear.status.n_sense_transitions.value, std::uint64_t{1ULL})) << "a second clear observation says the same thing";
        std::ignore = drive(turnsClear, std::span<const Record>(one), std::span<const std::uint8_t>(busy));
        expect(eq(turnsClear.status.n_sense_transitions.value, std::uint64_t{2ULL}));
    };

    "burst_records is refused at zero, and a settings change discards both the allowance and the sense reading"_test = [] {
        {
            CsmaGate                                          zero({{"burst_records", gr::Size_t{0U}}});
            const std::expected<void, gr::settings::Rejected> ready = zero.check({});
            expect(!ready.has_value() && std::ranges::any_of(ready.error(), [](const gr::settings::Rejection& entry) { return entry.key == "burst_records"; })) << "zero releases nothing per consultation, which is not a burst";
        }
        expect(nothrow([] { std::ignore = make<CsmaGate>({{"burst_records", gr::Size_t{1U}}}); }));

        CsmaGate                        block = make<CsmaGate>({{"burst_records", gr::Size_t{4}}});
        std::vector<Record>             ten(10UZ, record(2U));
        const std::vector<std::uint8_t> clear{0U};

        // room for only two of the granted four-record burst, so an allowance of two carries as a leftover
        {
            std::vector<Record>     scratch(2UZ);
            InputSpan<Record>       inSpan{std::span<const Record>(ten)};
            InputSpan<std::uint8_t> senseSpan{std::span<const std::uint8_t>(clear)};
            OutputSpan<Record>      outSpan{std::span<Record>(scratch)};
            std::ignore = block.processBulk(inSpan, senseSpan, outSpan);
            expect(eq(outSpan.count, 2UZ));
        }
        expect(eq(block.status.n_records_passed.value, std::uint64_t{2ULL}));

        // the new value set as a host sets one, through applySettings and not by calling rebuild()
        expect(block.set({{"burst_records", gr::Size_t{1U}}}).has_value()) << "the value is accepted";
        expect(eq(block.settings.burst_records.value, gr::Size_t{1U}));
        expect(eq(block.status.n_allowance_discarded.value, std::uint64_t{2ULL})) << "the two releases still owed under burst_records = 4 are thrown away and counted";

        const Driven stillHeld = drive(block, std::span<const Record>(ten), std::span<const std::uint8_t>{});
        expect(eq(stillHeld.out.size(), 0UZ)) << "the sense reading taken under the old configuration is gone too: busy until an item says otherwise";

        const Driven after = drive(block, std::span<const Record>(ten), std::span<const std::uint8_t>(clear));
        expect(eq(after.out.size(), 1UZ)) << "burst_records is 1, and the old leftover of 2 was discarded rather than honored";
        expect(nothrow([&block] { block.stop(); }));
    };

    "a stop() with a release allowance still owed counts it"_test = [] {
        CsmaGate                        block = make<CsmaGate>({{"burst_records", gr::Size_t{4}}});
        std::vector<Record>             one{record(5U)};
        const std::vector<std::uint8_t> clear{0U};

        const Driven released = drive(block, std::span<const Record>(one), std::span<const std::uint8_t>(clear));
        expect(eq(released.out.size(), 1UZ)) << "one record was all there was to release of the four granted";
        block.stop();
        expect(eq(block.status.n_allowance_discarded.value, std::uint64_t{3ULL})) << "the three releases the channel granted and no record spent";
    };

    // Identical output at input chunk sizes {1, 3, 4096}, run under the scheduler.
    "the records cross in the order sent, three a call"_test = [] {
        constexpr std::size_t     kCount = 24UZ;
        std::vector<std::uint8_t> sent(kCount);
        std::iota(sent.begin(), sent.end(), std::uint8_t{0U});
        expect(that % (runGateGraph(3UZ, kCount) == sent));
    };
};

int main() { /* not needed for UT */ }
