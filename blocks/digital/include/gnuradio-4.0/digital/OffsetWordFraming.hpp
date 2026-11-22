#ifndef GNURADIO_OFFSET_WORD_FRAMING_HPP
#define GNURADIO_OFFSET_WORD_FRAMING_HPP

#include <cstdint>
#include <deque>
#include <expected>
#include <format>
#include <optional>
#include <string>
#include <vector>

#include <gnuradio-4.0/Block.hpp>
#include <gnuradio-4.0/BlockRegistry.hpp>
#include <gnuradio-4.0/DataSet.hpp>
#include <gnuradio-4.0/Port.hpp>
#include <gnuradio-4.0/Tag.hpp>
#include <gnuradio-4.0/annotated.hpp>

#include <gnuradio-4.0/algorithm/digital/CyclicSyndrome.hpp>

namespace gr::blocks::digital {

GR_REGISTER_BLOCK(gr::blocks::digital::OffsetWordSync)

struct OffsetWordSync : Block<OffsetWordSync, NoTagPropagation> {
    using Description = Doc<R""(
@brief Block synchronization by coset offset words, with bits in and position-labeled data words out.

EN 50067 Annex C uses this scheme, and the block implements its general form. A systematic shortened cyclic block
has its checkword xored with one of a small set of offset words. The offset word names the block's position in a
cycle. The syndrome of a valid block equals its offset word. Framing recovery is therefore one polynomial reduction
and a lookup. The checkword is the sync, and there is no preamble.

Unlocked, the register slides bit by bit. It locks where the last block_bits validate as position 0. Locked, the
block tests every block against the position the cycle expects. It also accepts that position's stated alternate
unconditionally, since the bit that selects between a pair may sit in a lost block. Success and failure both emit
the block's data bits. The tags carry the position, whether the offset validated, and whether the alternate
matched. The block leaves the accept policy to a downstream assembler. A doubtful word gives the assembler more than
a silent gap. A failure advances the expected position. A lost block therefore costs a block and not the lock. After
`relock_failures` consecutive failures, the block returns to sliding acquisition.

A code of small minimum distance can hold offset pairs one bit error apart. RDS's C and D differ by exactly the
syndrome of bit 18. A lone validated block is therefore not authoritative about its position. Lock depends on the
offset sequence and never on one checkword.
)"">;

    PortIn<std::uint8_t, Async>   in;
    PortOut<std::uint16_t, Async> out;

    struct Settings {
        Annotated<gr::Size_t, Doc<"generator polynomial with its degree-check_bits term">>      polynomial = 0U;
        Annotated<gr::Size_t, Unit<"bit">, Doc<"checkword and offset word width">>              check_bits = 0U;
        Annotated<gr::Size_t, Unit<"bit">, Doc<"data width per block, at most 16">>             data_bits  = 0U;
        Annotated<std::vector<gr::Size_t>, Doc<"the cycle's offset words, position 0 first">>   offsets{};
        Annotated<gr::Size_t, Doc<"cycle position that also accepts alternate_word">>           alternate_position = 0xFFFFU;
        Annotated<gr::Size_t, Doc<"the alternate offset accepted at alternate_position">>       alternate_word     = 0U;
        Annotated<gr::Size_t, Doc<"consecutive failed positions before sliding acquisition">>   relock_failures    = 8U;
        Annotated<std::string, Doc<"the label written under the trigger_name key of the tags">> trigger_label      = std::string("offset_word");

        GR_MAKE_REFLECTABLE(Settings, polynomial, check_bits, data_bits, offsets, alternate_position, alternate_word, relock_failures, trigger_label);
    } settings;

    GR_MAKE_REFLECTABLE(OffsetWordSync, in, out, settings);

    std::uint64_t _register  = 0ULL;
    std::size_t   _bitsIn    = 0UZ; /// bits shifted since the last accepted boundary (locked) or since reset (sliding)
    bool          _locked    = false;
    std::size_t   _position  = 0UZ; /// the cycle position the next block is expected to carry
    std::size_t   _failures  = 0UZ;
    std::size_t   _blockBits = 26UZ;
    std::uint64_t _blockMask = 0ULL;

    std::optional<gr::digital::CyclicSyndrome> _code{};

    std::optional<gr::Refused> checkSettings(const Settings& s) const {
        if (s.offsets.value.empty()) {
            return gr::Refused(s.offsets, "required");
        }
        if (s.data_bits.value > 16U) {
            return gr::Refused(s.data_bits, std::format("above 16, the width of an output word: {}", s.data_bits.value));
        }
        std::expected<gr::digital::CyclicSyndrome, gr::Error> code = codeOf(s);
        if (!code) {
            gr::Refused refused;
            refused.add(s.polynomial, code.error().message);
            refused.add(s.check_bits, code.error().message);
            refused.add(s.data_bits, code.error().message);
            return refused;
        }
        for (const gr::Size_t word : s.offsets.value) {
            if (static_cast<std::uint64_t>(word) >> code->checkBits != 0ULL) {
                return gr::Refused(s.offsets, std::format("not within the {}-bit checkword: {:#x}", code->checkBits, static_cast<std::uint64_t>(word)));
            }
        }
        return {};
    }

    void applySettings(const Settings& s) {
        std::expected<gr::digital::CyclicSyndrome, gr::Error> code = codeOf(s);
        if (!code) {
            this->fail(s.polynomial, code.error().message);
            return;
        }
        _code      = *code;
        _blockBits = static_cast<std::size_t>(s.data_bits.value) + static_cast<std::size_t>(s.check_bits.value);
        _blockMask = (_blockBits == 64UZ) ? ~0ULL : ((1ULL << _blockBits) - 1ULL);
        reset();
    }

    void start() { reset(); }

    void reset() {
        _register = 0ULL;
        _bitsIn   = 0UZ;
        _locked   = false;
        _position = 0UZ;
        _failures = 0UZ;
    }

    [[nodiscard]] work::Status processBulk(InputSpanLike auto& inSpan, OutputSpanLike auto& outSpan) {
        if (!_code.has_value()) { // unconfigured, the block stays inert and frames on no arbitrary code
            std::ignore = inSpan.consume(0UZ);
            outSpan.publish(0UZ);
            return work::Status::ERROR;
        }
        const gr::digital::CyclicSyndrome& code    = *_code;
        const std::vector<gr::Size_t>&     offsets = settings.offsets.value;

        std::size_t made     = 0UZ;
        std::size_t consumed = 0UZ;
        for (; consumed < inSpan.size() && made < outSpan.size(); ++consumed) {
            _register = ((_register << 1U) | static_cast<std::uint64_t>(inSpan[consumed] != 0U ? 1U : 0U)) & _blockMask;
            ++_bitsIn;

            if (!_locked) {
                if (_bitsIn >= _blockBits && code.syndrome(_register) == static_cast<std::uint16_t>(offsets[0])) {
                    _locked   = true;
                    _position = 0UZ;
                    _failures = 0UZ;
                    emit(code, outSpan, made, true, false);
                    _bitsIn   = 0UZ;
                    _position = 1UZ % offsets.size(); // the locking block was position 0, and the next is expected one on
                }
                continue;
            }
            if (_bitsIn < _blockBits) {
                continue;
            }

            const std::uint16_t syndrome  = code.syndrome(_register);
            const bool          expected  = syndrome == static_cast<std::uint16_t>(offsets[_position]);
            const bool          alternate = _position == static_cast<std::size_t>(settings.alternate_position.value) && syndrome == static_cast<std::uint16_t>(settings.alternate_word.value);
            const bool          good      = expected || alternate;
            emit(code, outSpan, made, good, alternate);
            _bitsIn   = 0UZ;
            _position = (_position + 1UZ) % offsets.size();
            _failures = good ? 0UZ : _failures + 1UZ;
            if (_failures >= static_cast<std::size_t>(settings.relock_failures.value)) {
                // Sliding resumes with the register's history intact. The bits already seen may
                // hold the next lock.
                _locked   = false;
                _failures = 0UZ;
                _bitsIn   = _blockBits; // the register is full, and every further bit may be tested
            }
        }

        std::ignore = inSpan.consume(consumed);
        outSpan.publish(made);
        if (made == 0UZ && consumed == 0UZ) {
            return outSpan.size() == 0UZ ? work::Status::INSUFFICIENT_OUTPUT_ITEMS : work::Status::INSUFFICIENT_INPUT_ITEMS;
        }
        return work::Status::OK;
    }

private:
    [[nodiscard]] static std::expected<gr::digital::CyclicSyndrome, gr::Error> codeOf(const Settings& s) {
        try {
            return gr::digital::CyclicSyndrome(static_cast<std::uint32_t>(s.polynomial.value), static_cast<unsigned>(s.check_bits.value), static_cast<unsigned>(s.data_bits.value));
        } catch (const gr::exception& e) {
            return std::unexpected(gr::Error(e));
        }
    }

    void emit(const gr::digital::CyclicSyndrome& code, OutputSpanLike auto& outSpan, std::size_t& made, bool good, bool alternate) {
        // The position reported is the one this block occupies. On the sliding lock it is 0.
        outSpan[made] = static_cast<std::uint16_t>((_register >> code.checkBits) & ((1ULL << code.dataBits) - 1ULL));
        outSpan.publishTag(property_map{{gr::tag::TRIGGER_NAME.key(), settings.trigger_label.value}, //
                               {gr::tag::TRIGGER_OFFSET.key(), 0.0f},                                //
                               {gr::tag::TRIGGER_META_INFO.key(), property_map{{"position", static_cast<gr::Size_t>(_position)}, {"offset_ok", good}, {"alternate", alternate}}}},
            made);
        ++made;
    }
};

GR_REGISTER_BLOCK(gr::blocks::digital::GroupAssembler)

struct GroupAssembler : Block<GroupAssembler, NoTagPropagation> {
    using Description = Doc<R""(
@brief The N-of-M good-block gate, with position-labeled words in and one record per completed cycle out.

The block consumes the word stream `OffsetWordSync` emits. Each word is tagged with its cycle position and whether
its offset validated. The block assembles one `DataSet` record per completed cycle whose valid count reaches
`min_good`. A group with fewer good words is dropped and counted, and never published. The record port carries
accepted groups only. The record's data is the cycle's words in position order. Its metadata carries `protocol`,
`crc_ok` (every word valid), `good_words`, `alternate_positions` and `sequence`. `alternate_positions` lists the
positions that validated on their stated alternate. RDS reads its version bit there when block B was lost. A word
tagged position 0 always begins a new group. A relock upstream therefore cannot splice two half groups into one
record.
)"">;

    PortIn<std::uint16_t, Async>           in;
    PortOut<DataSet<std::uint16_t>, Async> out;

    struct Settings {
        Annotated<gr::Size_t, Doc<"words per cycle and per record">, Limits<Min<1U>>>                group_size = 4U;
        Annotated<gr::Size_t, Doc<"offset-valid words a group needs">>                               min_good   = 4U;
        Annotated<std::string, Doc<"record metadata protocol key and record signal name">>           protocol{};
        Annotated<std::string, Doc<"the upstream trigger_name label whose tags carry the position">> trigger_label = std::string("offset_word");

        GR_MAKE_REFLECTABLE(Settings, group_size, min_good, protocol, trigger_label);
    } settings;

    struct Status {
        Annotated<std::uint64_t, Doc<"groups dropped incomplete or below min_good">> n_groups_dropped = 0U;

        GR_MAKE_REFLECTABLE(Status, n_groups_dropped);
    } status;

    GR_MAKE_REFLECTABLE(GroupAssembler, in, out, settings, status);

    std::vector<std::uint16_t> _words{};
    std::vector<bool>          _good{};
    std::vector<gr::Size_t>    _alternates{};
    std::size_t                _filled   = 0UZ;
    std::uint64_t              _sequence = 0ULL;

    std::optional<gr::Refused> checkSettings(const Settings& s) const {
        if (s.min_good.value > s.group_size.value) {
            return gr::Refused(s.min_good, std::format("above group_size: {}", s.min_good.value));
        }
        if (s.protocol.value.empty()) {
            return gr::Refused(s.protocol, "required");
        }
        return {};
    }

    void applySettings(const Settings& s) {
        _words.assign(static_cast<std::size_t>(s.group_size.value), 0U);
        _good.assign(static_cast<std::size_t>(s.group_size.value), false);
        _alternates.clear();
        _filled = 0UZ;
    }

    void start() {
        std::fill(_good.begin(), _good.end(), false);
        _alternates.clear();
        _filled = 0UZ;
    }

    [[nodiscard]] work::Status processBulk(InputSpanLike auto& inSpan, OutputSpanLike auto& outSpan) {
        if (_words.size() != static_cast<std::size_t>(settings.group_size.value)) { // unconfigured, the block stays inert and places no word in an unsized group
            std::ignore = inSpan.consume(0UZ);
            outSpan.publish(0UZ);
            return work::Status::ERROR;
        }
        const property_map::key_type nameKey{gr::tag::TRIGGER_NAME.key()};
        const property_map::key_type metaKey{gr::tag::TRIGGER_META_INFO.key()};
        const auto                   size = static_cast<std::size_t>(settings.group_size.value);

        std::size_t made     = 0UZ;
        std::size_t consumed = 0UZ;
        for (; consumed < inSpan.size() && made < outSpan.size(); ++consumed) {
            // The word's annotation arrives as the trigger tag at its own index.
            std::size_t position  = size; // a word without a position cannot be placed
            bool        good      = false;
            bool        alternate = false;
            for (const gr::Tag& tag : inSpan.rawTags) {
                if (static_cast<std::size_t>(tag.index) != static_cast<std::size_t>(inSpan.streamIndex) + consumed) {
                    continue;
                }
                const auto label = tag.map.find(nameKey);
                if (label == tag.map.end() || label->second.value_or(std::string_view{}) != settings.trigger_label.value) {
                    continue;
                }
                if (const auto meta = tag.map.find(metaKey); meta != tag.map.end()) {
                    if (const auto* info = meta->second.get_if<property_map>(); info != nullptr) {
                        if (const auto at = info->find("position"); at != info->end()) {
                            position = static_cast<std::size_t>(at->second.value_or(gr::Size_t(size)));
                        }
                        if (const auto ok = info->find("offset_ok"); ok != info->end()) {
                            good = ok->second.value_or(false);
                        }
                        if (const auto alt = info->find("alternate"); alt != info->end()) {
                            alternate = alt->second.value_or(false);
                        }
                    }
                }
                break;
            }
            if (position >= size) {
                continue; // an unlabeled word belongs to no cycle
            }

            if (position == 0UZ) { // a new cycle starts clean, whatever was pending
                if (_filled != 0UZ) {
                    ++status.n_groups_dropped.value;
                }
                std::fill(_good.begin(), _good.end(), false);
                _alternates.clear();
                _filled = 0UZ;
            } else if (position != _filled) {
                // A word out of step means the cycle it belonged to is already lost.
                if (_filled != 0UZ) {
                    ++status.n_groups_dropped.value;
                    std::fill(_good.begin(), _good.end(), false);
                    _alternates.clear();
                    _filled = 0UZ;
                }
                continue;
            }

            _words[position] = inSpan[consumed];
            _good[position]  = good;
            if (alternate) {
                _alternates.push_back(static_cast<gr::Size_t>(position));
            }
            _filled = position + 1UZ;

            if (_filled == size) {
                std::size_t goodCount = 0UZ;
                for (const bool g : _good) {
                    goodCount += g ? 1UZ : 0UZ;
                }
                if (goodCount >= static_cast<std::size_t>(settings.min_good.value)) {
                    outSpan[made] = assemble(goodCount);
                    ++made;
                } else {
                    ++status.n_groups_dropped.value;
                }
                std::fill(_good.begin(), _good.end(), false);
                _alternates.clear();
                _filled = 0UZ;
            }
        }

        std::ignore = inSpan.consume(consumed);
        outSpan.publish(made);
        if (made == 0UZ && consumed == 0UZ) {
            return outSpan.size() == 0UZ ? work::Status::INSUFFICIENT_OUTPUT_ITEMS : work::Status::INSUFFICIENT_INPUT_ITEMS;
        }
        return work::Status::OK;
    }

private:
    [[nodiscard]] DataSet<std::uint16_t> assemble(std::size_t goodCount) {
        DataSet<std::uint16_t> record;
        record.signal_values.assign(_words.begin(), _words.end());
        record.extents.push_back(static_cast<std::int32_t>(_words.size()));
        record.signal_names.push_back(settings.protocol.value);
        record.timing_events.resize(1UZ);

        record.meta_information.resize(1UZ);
        property_map& map          = record.meta_information[0UZ];
        map["protocol"]            = settings.protocol.value;
        map["crc_ok"]              = goodCount == _words.size();
        map["good_words"]          = static_cast<gr::Size_t>(goodCount);
        map["alternate_positions"] = _alternates;
        map["sequence"]            = _sequence++;
        return record;
    }
};

} // namespace gr::blocks::digital

#endif // GNURADIO_OFFSET_WORD_FRAMING_HPP
