#ifndef GNURADIO_GRAPH_BRIDGE_HPP
#define GNURADIO_GRAPH_BRIDGE_HPP

#include <gnuradio-4.0/Block.hpp>
#include <gnuradio-4.0/BlockRegistry.hpp>
#include <gnuradio-4.0/Export.hpp>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <complex>
#include <condition_variable>
#include <cstdint>
#include <expected>
#include <format>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <source_location>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

namespace gr::blocks::basic {
using namespace gr;

GR_REGISTER_BLOCK(gr::blocks::basic::BridgeSink)
GR_REGISTER_BLOCK(gr::blocks::basic::BridgeSource)

/// The counters of a bridge. The registry returns them by name, without a handle on either block.
/// `overflows` counts the samples the producer side dropped since the last configure(). `capacity`
/// is the ring's size, `available` the samples waiting in it. `eos` is set once the producer has
/// latched end-of-stream. `position` is the stream index of the next sample the producer side
/// takes, counted since the last configure(). A gated ring counts the samples of each dropped
/// block in `overflows`, and not the samples between blocks.
struct BridgeCounters {
    std::uint64_t overflows = 0;
    std::size_t   capacity  = 0;
    std::size_t   available = 0;
    bool          eos       = false;
    std::uint64_t position  = 0;
};

/*!
 * @brief Bounded ring joining two independently scheduled flow graphs.
 *
 * The producer graph and the consumer graph run on separate schedulers. The consumer
 * graph can be torn down and rebuilt after a configuration change. The producer graph
 * keeps running through every rebuild. The ring's capacity bounds the end-to-end latency.
 *
 * A mutex guards the state. The owner holds the `shared_ptr<BridgeState>` and assigns the
 * same instance to both blocks after `emplaceBlock`. The blocks stay movable, and the
 * overflow counter stays readable from outside them.
 *
 * A gate set by gate() passes only part of the stream. The producer's stream is cut into periods
 * of `period` samples, and the ring keeps the first `blockLength` samples of each period as one
 * block and counts the rest without a copy. A block becomes readable when it is complete, the
 * drop-oldest policy drops whole blocks, and the consumer reads the blocks in order with nothing
 * between them. A consumer that cuts its input into windows of `blockLength` from the first sample
 * it reads therefore has each window one unbroken stretch of the producer's stream. A block length
 * of zero, the state after configure(), passes every sample.
 */
struct BridgeState {
    std::vector<std::complex<float>> ring;
    std::size_t                      cap   = 0; // ring capacity in samples
    std::size_t                      head  = 0; // index of the oldest valid sample
    std::size_t                      count = 0; // number of valid samples
    bool                             eos   = false;
    /// Overflow policy, chosen by the source of the producer graph. A real-time source
    /// cannot take backpressure. With `false` the sink drops the oldest samples and does not
    /// block the producer. A file source, or any source without a fixed rate, can take
    /// backpressure. With `true` the sink accepts only what fits. The rest stays in the
    /// upstream edge buffer and stalls the source. The sink does not block inside
    /// processBulk, where a block would trip the scheduler's stuck-block watchdog.
    bool                       backpressure = false;
    std::atomic<std::uint64_t> overflows{0};
    mutable std::mutex         mtx;
    std::condition_variable    cv;

    // The gate. `count` holds the unread samples of whole blocks, and `written` the samples of the
    // block in progress, which follow them in the ring.
    std::size_t   blockLength = 0;     // samples kept a period, 0 for every sample
    std::size_t   period      = 0;     // samples a period, at least blockLength
    std::size_t   phase       = 0;     // samples of the current period taken so far
    std::size_t   written     = 0;     // samples of the block in progress
    bool          writing     = false; // the current period's block is kept
    std::size_t   headTaken   = 0;     // samples of the oldest block already read
    std::uint64_t position    = 0;     // stream index of the next sample the producer side takes

    /// Sizes the ring and empties it. Call it on each build of the producer graph. `block`
    /// selects backpressure over drop-oldest. The gate opens, and the stream position starts again
    /// at zero.
    void configure(std::size_t capacity, bool block = false) {
        std::lock_guard lk(mtx);
        ring.assign(capacity, std::complex<float>{});
        cap          = capacity;
        head         = 0;
        count        = 0;
        eos          = false;
        backpressure = block;
        overflows.store(0);
        blockLength = 0;
        period      = 0;
        phase       = 0;
        position    = 0;
        emptyLocked();
        cv.notify_all();
    }

    /// Sizes the ring, empties it and sets the gate. The producer keeps the first `length` samples
    /// of every `periodSamples`, and the first period starts at the next sample the producer side
    /// takes. A `length` of zero opens the gate. A period shorter than the block takes the block's
    /// length.
    /// The stream position, the overflow counter and the policy are kept. A ring shorter than one
    /// block drops every block.
    void gate(std::size_t capacity, std::size_t length, std::size_t periodSamples) {
        std::lock_guard lk(mtx);
        ring.assign(capacity, std::complex<float>{});
        cap         = capacity;
        head        = 0;
        count       = 0;
        eos         = false;
        blockLength = length;
        period      = std::max(periodSamples, length);
        phase       = 0;
        emptyLocked();
        cv.notify_all();
    }

    /// Sets the period of a gated ring and keeps everything else. The block in progress is kept,
    /// and the next period starts where the new period ends the current one, at once when the
    /// current period has already run past it. The period is never shorter than a block. An open
    /// ring ignores the call.
    void setPeriod(std::size_t periodSamples) {
        std::lock_guard lk(mtx);
        if (blockLength != 0) {
            period = std::max(periodSamples, blockLength);
        }
    }

    /// Empties the ring and keeps its capacity. Call it on each build of the consumer graph.
    /// The gate and its period are kept, and the block in progress is dropped. The ring keeps no
    /// part of a block, so the next one begins with the following period.
    void clear() {
        {
            std::lock_guard lk(mtx);
            head  = 0;
            count = 0;
            eos   = false;
            emptyLocked();
        }
        cv.notify_all();
    }

    /// A consistent reading of the counters, taken under the lock.
    [[nodiscard]] BridgeCounters counters() const {
        std::lock_guard lk(mtx);
        return {overflows.load(std::memory_order_relaxed), cap, count, eos, position};
    }

    /// Latches end-of-stream. The consumer side drains the ring and then emits EoS.
    void setEos() {
        {
            std::lock_guard lk(mtx);
            eos = true;
        }
        cv.notify_all();
    }

    /// Copies `in` into the ring starting `offset` samples after the oldest valid sample, and
    /// wraps at the ring end. Called under the lock, with room for `in` already checked.
    void writeLocked(std::size_t offset, std::span<const std::complex<float>> in) {
        const std::size_t n     = in.size();
        const std::size_t tail  = (head + offset) % cap;
        const std::size_t first = std::min(n, cap - tail);
        std::copy_n(in.begin(), first, ring.begin() + static_cast<std::ptrdiff_t>(tail));
        if (n > first) {
            std::copy_n(in.begin() + static_cast<std::ptrdiff_t>(first), n - first, ring.begin());
        }
    }

    /// Appends exactly `n` samples at the tail and wraps at the ring end. The caller holds
    /// the lock and has checked the space.
    void appendLocked(std::span<const std::complex<float>> in, std::size_t n) {
        writeLocked(count, in.first(n));
        count += n;
    }

    /// Appends all of `in` under the drop-oldest policy. On overflow the oldest samples are
    /// dropped and counted. The producer does not block. A gated ring keeps only its blocks.
    void push(std::span<const std::complex<float>> in) {
        {
            std::lock_guard lk(mtx);
            pushLocked(in);
        }
        cv.notify_all();
    }

    /// Takes one span under the configured policy. Returns the samples to consume from the
    /// upstream edge. That is all of `in` for drop-oldest and what fit for backpressure. A gated
    /// ring takes all of `in` under drop-oldest whatever the policy, since its gate already
    /// discards most of the stream.
    std::size_t sink(std::span<const std::complex<float>> in) {
        std::unique_lock lk(mtx);
        if (backpressure) {
            const std::size_t took = acceptLocked(lk, in);
            lk.unlock();
            if (took > 0) {
                cv.notify_all();
            }
            return took;
        }
        pushLocked(in);
        lk.unlock();
        cv.notify_all();
        return in.size();
    }

    /// Waits up to 100 ms for data, then pops up to `out.size()` samples in chronological
    /// order. Returns the count popped. `eosOut` receives the EoS latch. The source emits
    /// DONE once the ring has drained after EoS. A gated ring hands out whole blocks only, a
    /// block across several calls when `out` is shorter than it.
    std::size_t popOrWait(std::span<std::complex<float>> out, bool& eosOut) {
        std::size_t n = 0;
        {
            std::unique_lock lk(mtx);
            cv.wait_for(lk, std::chrono::milliseconds(100), [this] { return count > 0 || eos; });
            eosOut = eos;
            if (count == 0 || cap == 0 || out.empty()) {
                return 0;
            }
            n                       = std::min(out.size(), count);
            const std::size_t first = std::min(n, cap - head);
            std::copy_n(ring.begin() + static_cast<std::ptrdiff_t>(head), first, out.begin());
            if (n > first) {
                std::copy_n(ring.begin(), n - first, out.begin() + static_cast<std::ptrdiff_t>(first));
            }
            if (blockLength != 0) {
                headTaken = (headTaken + n) % blockLength;
            }
            head = (head + n) % cap;
            count -= n;
        }
        cv.notify_all(); // wake a BridgeSink waiting on a full ring (backpressure mode)
        return n;
    }

private:
    /// Appends what fits under the backpressure policy, under the lock the caller holds in `lk`,
    /// and returns the count taken. No sample is dropped. On a full open ring it waits up to
    /// 10 ms for the consumer to drain it, releasing `lk`. The wait is well under the
    /// scheduler's stuck-block watchdog. Without it, the scheduler calls a BridgeSink that made
    /// no progress in a busy loop while the consumer graph is slower. The gate is read after the
    /// wait, so a ring gated meanwhile takes `in` through it.
    std::size_t acceptLocked(std::unique_lock<std::mutex>& lk, std::span<const std::complex<float>> in) {
        if (cap != 0 && blockLength == 0 && count == cap) {
            cv.wait_for(lk, std::chrono::milliseconds(10), [this] { return count < cap || eos; });
        }
        if (cap == 0) { // a gated ring of no capacity drops every block, and still takes the stream
            return blockLength != 0 ? in.size() : 0UZ;
        }
        if (blockLength != 0) {
            pushGatedLocked(in);
            return in.size();
        }
        const std::size_t took = std::min(in.size(), cap - count);
        if (took > 0) {
            appendLocked(in.first(took), took);
            position += took;
        }
        return took;
    }

    /// push() under the lock the caller holds.
    void pushLocked(std::span<const std::complex<float>> in) {
        if (cap == 0) {
            return;
        }
        if (blockLength != 0) {
            pushGatedLocked(in);
            return;
        }
        const std::size_t n = in.size();
        position += n;
        if (n >= cap) { // the input fills the whole ring, keep only its tail
            overflows.fetch_add(count + (n - cap), std::memory_order_relaxed);
            std::copy_n(in.end() - static_cast<std::ptrdiff_t>(cap), cap, ring.begin());
            head  = 0;
            count = cap;
        } else {
            const std::size_t space = cap - count;
            if (n > space) { // drop just enough oldest to fit
                const std::size_t drop = n - space;
                head                   = (head + drop) % cap;
                count -= drop;
                overflows.fetch_add(drop, std::memory_order_relaxed);
            }
            appendLocked(in, n);
        }
    }

    /// Forgets the block in progress and the reader's place in the oldest block. The next block
    /// starts with the next period.
    void emptyLocked() {
        written   = 0;
        writing   = false;
        headTaken = 0;
    }

    /// Drops the oldest whole block and counts its samples.
    void dropOldestLocked() {
        head = (head + blockLength) % cap;
        count -= blockLength;
        overflows.fetch_add(blockLength, std::memory_order_relaxed);
    }

    /// Opens the block of a new period. Whole oldest blocks are dropped until one more block
    /// fits. A block the reader has begun is never dropped: its rest would then reach the reader
    /// after samples it does not adjoin. When such a block holds the room, the new block is
    /// dropped instead.
    void beginBlockLocked() {
        written = 0;
        writing = false;
        while (cap - count < blockLength && count != 0UZ && headTaken == 0UZ) {
            dropOldestLocked();
        }
        if (cap - count < blockLength) {
            overflows.fetch_add(blockLength, std::memory_order_relaxed);
            return;
        }
        writing = true;
    }

    void pushGatedLocked(std::span<const std::complex<float>> in) {
        std::size_t at = 0UZ;
        while (at < in.size()) {
            if (phase >= period) {
                phase = 0UZ;
            }
            if (phase == 0UZ) {
                beginBlockLocked();
            }
            if (phase < blockLength) {
                const std::size_t n = std::min(blockLength - phase, in.size() - at);
                if (writing) {
                    writeLocked(count + written, in.subspan(at, n));
                    written += n;
                }
                phase += n;
                position += n;
                at += n;
                if (phase == blockLength && writing) {
                    count += blockLength;
                    written = 0;
                    writing = false;
                }
            } else {
                const std::size_t n = std::min(period - phase, in.size() - at);
                phase += n;
                position += n;
                at += n;
            }
        }
    }
};

/*!
 * @brief Bridge rings published by name, so a loaded graph can join one without a C++ handle.
 *
 * A settings map cannot carry a shared pointer. The two halves of an exported flow graph need
 * another way to name the same ring. The application creates the ring and publishes it here
 * under a name. Both graph files name that string in their `bridge_name` setting. The registry
 * follows `DataSinkRegistry`. It has one global instance and refuses a duplicate name. The
 * counters are readable from outside the blocks.
 */
class BridgeRegistry {
    mutable std::mutex                                  _mutex;
    std::map<std::string, std::shared_ptr<BridgeState>> _bridges;

public:
    // Returns an error for an empty name, a null state or a name already published, and leaves the registry unchanged.
    [[nodiscard]] std::expected<void, gr::Error> publish(std::string_view name, std::shared_ptr<BridgeState> state, std::source_location location = std::source_location::current()) {
        if (name.empty()) {
            return std::unexpected(gr::Error("Failed to publish a bridge under an empty name.", location));
        }
        if (state == nullptr) {
            return std::unexpected(gr::Error(std::format("Failed to publish bridge `{}`. The state is null.", name), location));
        }
        std::lock_guard lg{_mutex};
        if (!_bridges.try_emplace(std::string{name}, std::move(state)).second) {
            return std::unexpected(gr::Error(std::format("Failed to publish bridge `{}`. A bridge of that name is already published.", name), location));
        }
        return {};
    }

    [[nodiscard]] std::shared_ptr<BridgeState> find(std::string_view name) const {
        std::lock_guard lg{_mutex};
        const auto      it = _bridges.find(std::string{name});
        return it == _bridges.end() ? nullptr : it->second;
    }

    /// `find` for a block that joins by name. An unknown name returns an error that names it.
    [[nodiscard]] std::expected<std::shared_ptr<BridgeState>, gr::Error> require(std::string_view name, std::string_view blockName, std::source_location location = std::source_location::current()) const {
        std::shared_ptr<BridgeState> state = find(name);
        if (state == nullptr) {
            return std::unexpected(gr::Error(std::format("Block `{}` cannot join bridge `{}`. No bridge of that name is published.", blockName, name), location));
        }
        return state;
    }

    void withdraw(std::string_view name) {
        std::lock_guard lg{_mutex};
        _bridges.erase(std::string{name});
    }

    [[nodiscard]] std::optional<BridgeCounters> counters(std::string_view name) const {
        const std::shared_ptr<BridgeState> state = find(name);
        return state == nullptr ? std::nullopt : std::optional<BridgeCounters>{state->counters()};
    }
};

GNURADIO_EXPORT inline BridgeRegistry& globalBridgeRegistry() {
    static BridgeRegistry instance;
    return instance;
}

namespace detail {

// Called from the apply hook, since a loaded graph applies its settings at init, and from start(), which joins the
// ring again after stop() let it go. A BridgeSource without a ring returns DONE on its first work call.
// An empty name keeps a ring assigned in code, and clears one an earlier name joined.
[[nodiscard]] inline std::expected<void, gr::Error> rebindBridge(std::shared_ptr<BridgeState>& bridge, std::string_view oldName, std::string_view bridgeName, std::string_view blockName) {
    if (bridgeName.empty()) {
        if (!oldName.empty()) {
            bridge.reset();
        }
        return {};
    }
    std::expected<std::shared_ptr<BridgeState>, gr::Error> joined = globalBridgeRegistry().require(bridgeName, blockName);
    if (!joined) {
        return std::unexpected(std::move(joined.error()));
    }
    bridge = std::move(*joined);
    return {};
}

} // namespace detail

struct BridgeSink : Block<BridgeSink> {
    using Description = Doc<R""(@brief Pushes its input into the shared BridgeState ring of a GraphBridge, at the end of the producer graph.

Assign the shared `BridgeState` after `emplaceBlock`, or set `bridge_name` to a name the
application has published in the global bridge registry. A graph loaded from a file reaches
its ring by that name, since a settings map cannot carry the ring. A start after a stop joins
the named ring again. Without either the block consumes and discards its input.)"">;

    PortIn<std::complex<float>> in;

    struct Settings {
        Annotated<std::string, Doc<"bridge name">, Visible> bridge_name = "";

        GR_MAKE_REFLECTABLE(Settings, bridge_name);
    } settings;

    GR_MAKE_REFLECTABLE(BridgeSink, in, settings);

    std::shared_ptr<BridgeState> bridge;

    void applySettings(const Settings& s, const Settings& old) {
        if (!s.bridge_name.changed()) {
            return;
        }
        if (std::expected<void, gr::Error> joined = detail::rebindBridge(bridge, old.bridge_name.value, s.bridge_name.value, this->name.value); !joined) {
            this->fail(s.bridge_name, joined.error().message);
        }
    }

    void start() {
        if (bridge || settings.bridge_name.value.empty()) {
            return;
        }
        if (std::expected<void, gr::Error> joined = detail::rebindBridge(bridge, {}, settings.bridge_name.value, this->name.value); !joined) {
            throw gr::exception(joined.error().message, joined.error().sourceLocation);
        }
    }

    void stop() noexcept {
        if (!settings.bridge_name.value.empty()) {
            bridge.reset();
        }
    }

    // An InputSpanLike span lets backpressure mode consume only what fit. The partial
    // consume stalls the upstream source.
    /// Answers `INSUFFICIENT_OUTPUT_ITEMS` when a backpressured ring takes none of a non-empty
    /// input, and `OK` otherwise.
    work::Status processBulk(InputSpanLike auto& inSpan) {
        std::size_t took = inSpan.size();
        if (bridge) {
            took = bridge->sink(std::span<const std::complex<float>>(inSpan.data(), inSpan.size()));
        }
        std::ignore = inSpan.consume(took);
        return took == 0UZ && inSpan.size() > 0UZ ? work::Status::INSUFFICIENT_OUTPUT_ITEMS : work::Status::OK;
    }
};

struct BridgeSource : Block<BridgeSource> {
    using Description = Doc<R""(@brief Pops samples from the shared BridgeState ring of a GraphBridge, at the start of the consumer graph.

The block waits on a condition variable and does not poll. An idle bridge does not spin the
scheduler. The block emits DONE once the ring has drained and the producer side has latched
EoS. It gets its ring in the two ways `BridgeSink` does. The ring is assigned after
`emplaceBlock` or named through `bridge_name` in the global bridge registry.)"">;

    PortOut<std::complex<float>> out;

    struct Settings {
        Annotated<std::string, Doc<"bridge name">, Visible> bridge_name = "";

        GR_MAKE_REFLECTABLE(Settings, bridge_name);
    } settings;

    GR_MAKE_REFLECTABLE(BridgeSource, out, settings);

    std::shared_ptr<BridgeState> bridge;

    void applySettings(const Settings& s, const Settings& old) {
        if (!s.bridge_name.changed()) {
            return;
        }
        if (std::expected<void, gr::Error> joined = detail::rebindBridge(bridge, old.bridge_name.value, s.bridge_name.value, this->name.value); !joined) {
            this->fail(s.bridge_name, joined.error().message);
        }
    }

    void start() {
        if (bridge || settings.bridge_name.value.empty()) {
            return;
        }
        if (std::expected<void, gr::Error> joined = detail::rebindBridge(bridge, {}, settings.bridge_name.value, this->name.value); !joined) {
            throw gr::exception(joined.error().message, joined.error().sourceLocation);
        }
    }

    void stop() noexcept {
        if (!settings.bridge_name.value.empty()) {
            bridge.reset();
        }
    }

    /// Answers `OK` when it published, `DONE` once the ring has drained after end-of-stream, and
    /// `INSUFFICIENT_INPUT_ITEMS` when the wait ends on an empty ring. The scheduler keeps calling a
    /// block that answers that status. The framework's zero-progress report counts only an `OK`.
    work::Status processBulk(OutputSpanLike auto& outSpan) {
        if (!bridge) {
            outSpan.publish(0);
            return work::Status::DONE;
        }
        bool              eos = false;
        const std::size_t n   = bridge->popOrWait(std::span<std::complex<float>>(outSpan.data(), outSpan.size()), eos);
        outSpan.publish(n);
        if (n == 0 && eos) { // ring drained after the producer finished, propagate EoS
            return work::Status::DONE;
        }
        return n == 0UZ ? work::Status::INSUFFICIENT_INPUT_ITEMS : work::Status::OK;
    }
};

} // namespace gr::blocks::basic

#endif // GNURADIO_GRAPH_BRIDGE_HPP
