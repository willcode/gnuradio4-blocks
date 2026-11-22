#include <boost/ut.hpp>

#include <gnuradio-4.0/Graph.hpp>
#include <gnuradio-4.0/Scheduler.hpp>

#include <gnuradio-4.0/basic/GraphBridge.hpp>
#include <gnuradio-4.0/testing/TestSpans.hpp>

#include <complex>
#include <cstdint>
#include <format>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace gr::blocks::basic::graph_bridge_test {

using C = std::complex<float>;

C sample(int i) { return C{static_cast<float>(i), 0.0f}; }

std::vector<C> seq(int a, int b) { // [a, b)
    std::vector<C> v;
    for (int i = a; i < b; ++i) {
        v.push_back(sample(i));
    }
    return v;
}

bool matchesFrom(std::span<const C> got, int first) {
    for (std::size_t i = 0UZ; i < got.size(); ++i) {
        if (got[i] != sample(first + static_cast<int>(i))) {
            return false;
        }
    }
    return true;
}

struct CollectSink : Block<CollectSink> {
    PortIn<C> in;
    GR_MAKE_REFLECTABLE(CollectSink, in);

    std::vector<C> collected;

    work::Status processBulk(std::span<const C> input) {
        collected.insert(collected.end(), input.begin(), input.end());
        return work::Status::OK;
    }
};

using TestIn  = gr::blocks::testing::span::InputSpan<C>;
using TestOut = gr::blocks::testing::span::OutputSpan<C>;

} // namespace gr::blocks::basic::graph_bridge_test

const boost::ut::suite GraphBridgeTests = [] {
    using namespace boost::ut;
    using namespace gr::blocks::basic;
    using namespace gr::blocks::basic::graph_bridge_test;

    "drop-oldest on partial overflow"_test = [] {
        BridgeState b;
        b.configure(8UZ);
        b.push(seq(0, 6));
        b.push(seq(6, 10)); // 10 samples into capacity 8 drop the oldest two

        std::vector<C> out(8UZ);
        bool           eos = false;
        expect(eq(b.popOrWait(out, eos), 8UZ));
        expect(matchesFrom(out, 2));
        expect(eq(b.overflows.load(), 2UZ));
    };

    "single push larger than the ring keeps only its tail"_test = [] {
        BridgeState b;
        b.configure(8UZ);
        b.push(seq(0, 20)); // keeps 12..19

        std::vector<C> out(8UZ);
        bool           eos = false;
        expect(eq(b.popOrWait(out, eos), 8UZ));
        expect(matchesFrom(out, 12));
        expect(eq(b.overflows.load(), 12UZ));
    };

    "backpressure accepts only what fits and never drops"_test = [] {
        BridgeState b;
        b.configure(8UZ, /*block=*/true);
        expect(eq(b.sink(seq(0, 5)), 5UZ));  // fits entirely
        expect(eq(b.sink(seq(5, 20)), 3UZ)); // only the remaining space is taken
        expect(eq(b.count, 8UZ));
        expect(eq(b.overflows.load(), 0UZ)); // the rest stays upstream instead

        std::vector<C> out(8UZ);
        bool           eos = false;
        expect(eq(b.popOrWait(out, eos), 8UZ));
        expect(matchesFrom(out, 0));
    };

    "clear() empties the ring and resets EoS"_test = [] {
        BridgeState b;
        b.configure(8UZ);
        b.push(seq(0, 5));
        b.setEos();
        b.clear();
        expect(eq(b.count, 0UZ));
        expect(!b.eos);
    };

    "BridgeSource drains the ring in order, then emits DONE"_test = [] {
        constexpr std::size_t kSamples = 5000UZ;

        auto bridge = std::make_shared<BridgeState>();
        bridge->configure(1UZ << 16);
        bridge->push(seq(0, static_cast<int>(kSamples)));
        bridge->setEos(); // the producer finished, so the source drains and then answers DONE

        gr::Graph flow;
        auto&     src = flow.emplaceBlock<BridgeSource>();
        src.bridge    = bridge;
        auto& sink    = flow.emplaceBlock<CollectSink>();
        expect(flow.connect<"out", "in">(src, sink).has_value());

        gr::scheduler::Simple<> sched;
        expect(sched.exchange(std::move(flow)).has_value());
        expect(sched.runAndWait().has_value()) << "scheduler must terminate on the propagated DONE";

        expect(eq(sink.collected.size(), kSamples));
        expect(matchesFrom(sink.collected, 0));
    };

    "BridgeSource answers INSUFFICIENT_INPUT_ITEMS on an empty ring, OK when it published"_test = [] {
        auto bridge = std::make_shared<BridgeState>();
        bridge->configure(8UZ);
        BridgeSource src;
        src.bridge = bridge;

        std::vector<C> room(8UZ);
        TestOut        idle{std::span<C>(room)};
        expect(src.processBulk(idle) == gr::work::Status::INSUFFICIENT_INPUT_ITEMS) << "an empty ring is a wait for input";
        expect(eq(idle.count, 0UZ));

        bridge->push(seq(0, 3));
        TestOut fed{std::span<C>(room)};
        expect(src.processBulk(fed) == gr::work::Status::OK);
        expect(eq(fed.count, 3UZ));
        expect(matchesFrom(std::span<const C>(room).first(3UZ), 0));

        bridge->setEos();
        TestOut drained{std::span<C>(room)};
        expect(src.processBulk(drained) == gr::work::Status::DONE);
        expect(eq(drained.count, 0UZ));
    };

    "a full backpressured BridgeSink answers INSUFFICIENT_OUTPUT_ITEMS and consumes nothing"_test = [] {
        const std::vector<C> fill = seq(0, 8);
        const std::vector<C> more = seq(8, 12);

        auto backpressured = std::make_shared<BridgeState>();
        backpressured->configure(8UZ, /*block=*/true);
        BridgeSink held;
        held.bridge = backpressured;
        TestIn filling{std::span<const C>(fill)};
        expect(held.processBulk(filling) == gr::work::Status::OK);
        expect(eq(filling.consumed, 8UZ));
        TestIn refused{std::span<const C>(more)};
        expect(held.processBulk(refused) == gr::work::Status::INSUFFICIENT_OUTPUT_ITEMS) << "a full ring is a wait for room";
        expect(eq(refused.consumed, 0UZ));
        expect(eq(backpressured->counters().available, 8UZ));

        auto dropping = std::make_shared<BridgeState>();
        dropping->configure(8UZ);
        BridgeSink lossy;
        lossy.bridge = dropping;
        TestIn full{std::span<const C>(fill)};
        expect(lossy.processBulk(full) == gr::work::Status::OK);
        TestIn overflowing{std::span<const C>(more)};
        expect(lossy.processBulk(overflowing) == gr::work::Status::OK) << "drop-oldest takes every sample";
        expect(eq(overflowing.consumed, 4UZ));
        expect(eq(dropping->overflows.load(), 4UZ));
    };
};

int main() { /* not needed for UT */ }
