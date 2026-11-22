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

    "a gated ring keeps the first block of each period, whole and in order"_test = [] {
        BridgeState b;
        b.gate(16UZ, 4UZ, 10UZ);
        b.push(seq(0, 35)); // blocks at 0, 10, 20 and 30
        std::vector<C> out(16UZ);
        bool           eos = false;
        expect(eq(b.popOrWait(out, eos), 16UZ));
        for (std::size_t k = 0UZ; k < 4UZ; ++k) {
            expect(matchesFrom(std::span<const C>(out).subspan(4UZ * k, 4UZ), static_cast<int>(10UZ * k))) << "block" << k;
        }
        const BridgeCounters c = b.counters();
        expect(eq(c.position, 35ULL));
        expect(eq(c.overflows, 0ULL)) << "the samples between blocks are not drops";
    };

    "a gated block split across pushes is readable only when whole"_test = [] {
        BridgeState b;
        b.gate(16UZ, 4UZ, 10UZ);
        b.push(seq(0, 2));
        b.push(seq(2, 3));
        expect(eq(b.counters().available, 0UZ));
        b.push(seq(3, 12)); // completes the block at 0 and starts the one at 10
        expect(eq(b.counters().available, 4UZ));
        std::vector<C> out(16UZ);
        bool           eos = false;
        expect(eq(b.popOrWait(out, eos), 4UZ));
        expect(matchesFrom(std::span<const C>(out).first(4UZ), 0));
        b.push(seq(12, 14));
        expect(eq(b.popOrWait(out, eos), 4UZ));
        expect(matchesFrom(std::span<const C>(out).first(4UZ), 10));
    };

    "a gated reader takes a block across several calls"_test = [] {
        BridgeState b;
        b.gate(16UZ, 4UZ, 10UZ);
        b.push(seq(0, 25));
        std::vector<C> got;
        std::vector<C> out(3UZ);
        bool           eos = false;
        while (std::size_t n = b.popOrWait(out, eos)) {
            got.insert(got.end(), out.begin(), out.begin() + static_cast<std::ptrdiff_t>(n));
        }
        expect(eq(got.size(), 12UZ));
        expect(matchesFrom(std::span<const C>(got).first(4UZ), 0));
        expect(matchesFrom(std::span<const C>(got).subspan(4UZ, 4UZ), 10));
        expect(matchesFrom(std::span<const C>(got).subspan(8UZ, 4UZ), 20));
    };

    "a full gated ring drops whole oldest blocks"_test = [] {
        BridgeState b;
        b.gate(8UZ, 4UZ, 5UZ);
        b.push(seq(0, 20)); // blocks at 0, 5, 10 and 15 into room for two
        std::vector<C> out(8UZ);
        bool           eos = false;
        expect(eq(b.popOrWait(out, eos), 8UZ));
        expect(matchesFrom(std::span<const C>(out).first(4UZ), 10));
        expect(matchesFrom(std::span<const C>(out).subspan(4UZ), 15));
        expect(eq(b.counters().overflows, 8ULL)) << "a dropped block counts its samples";
    };

    "a gated ring keeps the block its reader has begun and drops the new one"_test = [] {
        BridgeState b;
        b.gate(8UZ, 4UZ, 5UZ);
        b.push(seq(0, 10)); // blocks at 0 and 5 fill the ring
        std::vector<C> two(2UZ);
        bool           eos = false;
        expect(eq(b.popOrWait(two, eos), 2UZ));
        expect(matchesFrom(two, 0));
        b.push(seq(10, 15)); // the block at 10 finds no room the reader has not begun
        std::vector<C> rest(8UZ);
        expect(eq(b.popOrWait(rest, eos), 6UZ));
        expect(matchesFrom(std::span<const C>(rest).first(2UZ), 2));
        expect(matchesFrom(std::span<const C>(rest).subspan(2UZ, 4UZ), 5));
        expect(eq(b.counters().overflows, 4ULL)) << "the new block is dropped";
        b.push(seq(15, 20));
        expect(eq(b.popOrWait(rest, eos), 4UZ));
        expect(matchesFrom(std::span<const C>(rest).first(4UZ), 15));
    };

    "a period change keeps the block in progress and moves the next one"_test = [] {
        BridgeState b;
        b.gate(32UZ, 4UZ, 10UZ);
        b.push(seq(0, 12)); // the block at 10 is in progress
        b.setPeriod(6UZ);
        b.push(seq(12, 30)); // then blocks at 16, 22 and 28 (the last in progress)
        std::vector<C> out(32UZ);
        bool           eos = false;
        expect(eq(b.popOrWait(out, eos), 16UZ));
        expect(matchesFrom(std::span<const C>(out).first(4UZ), 0));
        expect(matchesFrom(std::span<const C>(out).subspan(4UZ, 4UZ), 10));
        expect(matchesFrom(std::span<const C>(out).subspan(8UZ, 4UZ), 16));
        expect(matchesFrom(std::span<const C>(out).subspan(12UZ, 4UZ), 22));

        BridgeState late;
        late.gate(32UZ, 4UZ, 10UZ);
        late.push(seq(0, 8)); // past the block, between periods
        late.setPeriod(6UZ);  // the current period has run past the new one, so the next starts at once
        late.push(seq(8, 20));
        expect(eq(late.popOrWait(out, eos), 12UZ));
        expect(matchesFrom(std::span<const C>(out).first(4UZ), 0));
        expect(matchesFrom(std::span<const C>(out).subspan(4UZ, 4UZ), 8));
        expect(matchesFrom(std::span<const C>(out).subspan(8UZ, 4UZ), 14));

        BridgeState open;
        open.configure(8UZ);
        open.setPeriod(3UZ);
        open.push(seq(0, 5));
        expect(eq(open.popOrWait(out, eos), 5UZ)) << "an open ring ignores a period";
    };

    "clear() keeps the gate and drops the block in progress"_test = [] {
        BridgeState b;
        b.gate(32UZ, 4UZ, 10UZ);
        b.push(seq(0, 12));
        b.clear();
        b.push(seq(12, 25)); // the rest of the block at 10 is not kept, the block at 20 is
        std::vector<C> out(32UZ);
        bool           eos = false;
        expect(eq(b.popOrWait(out, eos), 4UZ));
        expect(matchesFrom(std::span<const C>(out).first(4UZ), 20));
    };

    "gate() keeps the stream position and the overflow count, configure() starts both again"_test = [] {
        BridgeState b;
        b.configure(4UZ);
        b.push(seq(0, 6)); // two dropped
        b.gate(16UZ, 4UZ, 8UZ);
        b.push(seq(6, 22)); // blocks at stream 6 and 14
        std::vector<C> out(16UZ);
        bool           eos = false;
        expect(eq(b.popOrWait(out, eos), 8UZ));
        expect(matchesFrom(std::span<const C>(out).first(4UZ), 6));
        expect(matchesFrom(std::span<const C>(out).subspan(4UZ, 4UZ), 14));
        expect(eq(b.counters().position, 22ULL));
        expect(eq(b.counters().overflows, 2ULL));
        b.gate(16UZ, 0UZ, 0UZ); // open again
        b.push(seq(22, 25));
        expect(eq(b.popOrWait(out, eos), 3UZ));
        expect(matchesFrom(std::span<const C>(out).first(3UZ), 22));
        b.configure(16UZ);
        expect(eq(b.counters().position, 0ULL));
        expect(eq(b.counters().overflows, 0ULL));
    };

    "a gated BridgeSink consumes every sample whatever the policy"_test = [] {
        const std::vector<C> input = seq(0, 30);
        auto                 state = std::make_shared<BridgeState>();
        state->configure(8UZ, /*block=*/true);
        state->gate(8UZ, 4UZ, 10UZ);
        BridgeSink sink;
        sink.bridge = state;
        TestIn span{std::span<const C>(input)};
        expect(sink.processBulk(span) == gr::work::Status::OK);
        expect(eq(span.consumed, 30UZ));
        std::vector<C> out(8UZ);
        bool           eos = false;
        expect(eq(state->popOrWait(out, eos), 8UZ));
        expect(matchesFrom(std::span<const C>(out).first(4UZ), 10)) << "the oldest block made room";
        expect(matchesFrom(std::span<const C>(out).subspan(4UZ), 20));
    };
};

int main() { /* not needed for UT */ }
