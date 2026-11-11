#include <boost/ut.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <complex>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <expected>
#include <filesystem>
#include <format>
#include <iterator>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gnuradio-4.0/algorithm/sigmf/Json.hpp>
#include <gnuradio-4.0/algorithm/sigmf/SampleCodec.hpp>
#include <gnuradio-4.0/algorithm/sigmf/SigMfDocument.hpp>
#include <gnuradio-4.0/algorithm/sigmf/SigMfMetadata.hpp>
#include <gnuradio-4.0/algorithm/sigmf/SigMfPaths.hpp>

// SigMF is an interchange format. The assertions below check bytes wherever another program would see bytes. The
// canonical recording's metadata is derived by hand and compared in full. The scaling tables are compared as dataset
// bytes. The tests cover every refusal the document layer can express. The datatype alphabet is generated from the
// grammar, not listed. Nothing here opens a file or instantiates a block.

namespace {

using namespace boost::ut;
using namespace std::string_literals;
using namespace std::string_view_literals;

namespace sigmf = gr::sigmf;
namespace json  = gr::sigmf::json;

/// Anchor A. Eight complex samples at 48 kHz, one capture segment and one annotation.
constexpr std::array<std::complex<float>, 8> kAnchorSamples{
    std::complex<float>{0.0f, 0.0f},   //
    std::complex<float>{1.0f, 0.0f},   //
    std::complex<float>{0.0f, 1.0f},   //
    std::complex<float>{-1.0f, 0.0f},  //
    std::complex<float>{0.0f, -1.0f},  //
    std::complex<float>{0.5f, 0.5f},   //
    std::complex<float>{-0.5f, 0.5f},  //
    std::complex<float>{0.25f, -0.75f} //
};

[[nodiscard]] sigmf::Metadata anchorMetadata() {
    sigmf::Metadata metadata;
    metadata.global.datatype   = "cf32_le";
    metadata.global.version    = "1.2.6";
    metadata.global.sampleRate = 48000.0;
    metadata.global.recorder   = "gnuradio4";

    sigmf::Capture capture;
    capture.sampleStart = 0U;
    capture.frequency   = 433921337.0;
    capture.datetime    = "2026-08-26T12:00:00.000000Z";
    metadata.captures.push_back(std::move(capture));

    sigmf::Annotation annotation;
    annotation.sampleStart = 4U;
    annotation.sampleCount = 2U;
    annotation.label       = "burst";
    metadata.annotations.push_back(std::move(annotation));
    return metadata;
}

/// Wrap `body` as the `global` object of an otherwise minimal document.
[[nodiscard]] std::string documentWithGlobal(std::string_view body) { return std::format(R"({{"global": {{{}}}, "captures": [{{"core:sample_start": 0}}], "annotations": []}})", body); }

[[nodiscard]] std::string documentWithCaptures(std::string_view captures) { return std::format(R"({{"global": {{"core:datatype": "cf32_le", "core:version": "1.2.0"}}, "captures": {}, "annotations": []}})", captures); }

/// Parse `text` and return the refusal code, or "ok" when it is accepted.
[[nodiscard]] std::string refusalOf(std::string_view text, const sigmf::Limits& limits = sigmf::Limits{}) {
    sigmf::ParseCounters counters;
    auto                 parsed = sigmf::parse(text, limits, counters);
    if (!parsed) {
        return parsed.error().code;
    }
    if (auto refused = sigmf::validateForStreaming(*parsed); refused) {
        return refused->code;
    }
    return "ok";
}

[[nodiscard]] std::string parseRefusal(std::string_view text) {
    auto document = json::parse(text);
    return document ? std::string("ok") : document.error().message;
}

[[nodiscard]] std::string hexOf(std::span<const std::byte> bytes) {
    std::string out;
    for (const std::byte value : bytes) {
        out.append(std::format("{:02X}", std::to_integer<unsigned>(value)));
    }
    return out;
}

const suite<"SigMF metadata document"> _metadata = [] {
    "determinism is a property, not a habit"_test = [] {
        sigmf::Metadata forward = anchorMetadata();
        forward.global.extra    = json::Value::makeObject();
        forward.global.extra.append("antenna:gain", json::Value::fromDouble(12.5));
        forward.global.extra.append("aardvark:count", json::Value::fromUnsigned(3U));
        forward.captures.push_back([] {
            sigmf::Capture later;
            later.sampleStart = 4U;
            return later;
        }());

        sigmf::Metadata reversed = anchorMetadata();
        reversed.global.extra    = json::Value::makeObject();
        reversed.global.extra.append("aardvark:count", json::Value::fromUnsigned(3U));
        reversed.global.extra.append("antenna:gain", json::Value::fromDouble(12.5));
        reversed.captures.insert(reversed.captures.begin(), [] {
            sigmf::Capture later;
            later.sampleStart = 4U;
            return later;
        }());
        std::ranges::stable_sort(reversed.captures, [](const auto& lhs, const auto& rhs) { return lhs.sampleStart < rhs.sampleStart; });

        const auto forwardText  = sigmf::write(forward);
        const auto reversedText = sigmf::write(reversed);
        expect(forwardText.has_value() && reversedText.has_value());
        expect(eq(*forwardText, *reversedText)) << "two equal documents serialize to identical bytes";
        expect(forwardText->find("\"aardvark:count\"") < forwardText->find("\"antenna:gain\"")) << "carried keys are written in lexicographic byte order";
    };

    "float emission is shortest round-trip, asserted as exactness"_test = [] {
        for (const double frequency : {100000000.0, 145825000.0, 433920000.0, 433921337.0, 1090000000.0, 2400000001.0}) {
            sigmf::Metadata metadata       = anchorMetadata();
            metadata.captures[0].frequency = frequency;
            const auto text                = sigmf::write(metadata);
            expect(text.has_value());
            sigmf::ParseCounters counters;
            const auto           back = sigmf::parse(*text, sigmf::Limits{}, counters);
            expect(back.has_value());
            expect(back->captures[0].frequency.has_value());
            expect(std::bit_cast<std::uint64_t>(*back->captures[0].frequency) == std::bit_cast<std::uint64_t>(frequency)) << std::format("{} did not survive bit-exactly", frequency);
        }

        expect(eq(json::write(json::Value::fromDouble(433921337.0)), "433921337\n"s)) << "fixed notation is shorter here";
        expect(eq(json::write(json::Value::fromDouble(100000000.0)), "1e+08\n"s)) << "the exponent form is pinned as intended";
        expect(eq(json::write(json::Value::fromDouble(48000.0)), "48000\n"s));
        expect(eq(json::write(json::Value::fromDouble(61440000.0)), "61440000\n"s));
    };

    "the integer rule, all arms"_test = [] {
        sigmf::ParseCounters counters;
        auto                 exact = sigmf::parse(documentWithCaptures(R"([{"core:sample_start": 9007199254740993}])"), sigmf::Limits{}, counters);
        expect(exact.has_value());
        expect(eq(exact->captures[0].sampleStart, std::uint64_t{9007199254740993U})) << "2^53 + 1 is not 2^53";

        expect(eq(refusalOf(documentWithCaptures(R"([{"core:sample_start": 18446744073709551616}])")), "index_overflow"s));
        expect(eq(refusalOf(documentWithCaptures(R"([{"core:sample_start": -1}])")), "negative_index"s));
        expect(eq(refusalOf(documentWithCaptures(R"([{"core:sample_start": 4096.5}])")), "non_integral_index"s));
        expect(eq(refusalOf(documentWithCaptures(R"([{"core:sample_start": 4.096e3}])")), "non_integral_index"s));

        for (const std::string_view token : {"4096.0"sv, "4096.00"sv}) {
            sigmf::ParseCounters tolerated;
            const auto           parsed = sigmf::parse(documentWithCaptures(std::format(R"([{{"core:sample_start": {}}}])", token)), sigmf::Limits{}, tolerated);
            expect(parsed.has_value());
            expect(eq(parsed->captures[0].sampleStart, std::uint64_t{4096U}));
            expect(eq(tolerated.nIntegralFloatIndices, std::uint64_t{1U})) << "every tolerance leaves a count behind";
        }

        sigmf::ParseCounters wide;
        const auto           large = sigmf::parse(documentWithCaptures(R"([{"core:sample_start": 9007199254740993.0}])"), sigmf::Limits{}, wide);
        expect(large.has_value());
        expect(eq(large->captures[0].sampleStart, std::uint64_t{9007199254740993U})) << "the text path never touched a double";
        expect(eq(wide.nIntegralFloatIndices, std::uint64_t{1U}));
    };

    "every refusal the document layer can express"_test = [] {
        expect(eq(refusalOf("{"), "meta_unparsable"s));
        expect(eq(refusalOf("[1, 2]"), "meta_not_object"s));
        expect(eq(refusalOf(R"({"captures": [], "annotations": []})"), "missing_global"s));
        expect(eq(refusalOf(R"({"global": {}, "annotations": []})"), "missing_captures"s));
        expect(eq(refusalOf(documentWithGlobal(R"("core:datatype": "cf32_le")")), "missing_version"s));
        expect(eq(refusalOf(documentWithGlobal(R"("core:version": "2.0.0")")), "future_version"s));
        expect(eq(refusalOf(documentWithGlobal(R"("core:version": "0.0.2")")), "legacy_version"s));
        expect(eq(refusalOf(R"({"global": {"core:version": "1.2.0", "core:version": "1.2.0"}, "captures": [], "annotations": []})"), "duplicate_key"s));
        expect(eq(refusalOf(documentWithGlobal(R"("core:version": "1.2.0", "core:metadata_only": true)")), "metadata_only"s));
        expect(eq(refusalOf(R"({"global": {"core:version": "1.2.0", "core:num_channels": 0}, "captures": [{"core:sample_start": 0}], "annotations": []})"), "num_channels_zero"s));
        expect(eq(refusalOf(R"({"global": {"core:version": "1.2.0", "core:offset": 16}, "captures": [{"core:sample_start": 8}], "annotations": []})"), "index_below_offset"s));
        expect(eq(refusalOf(R"({"global": {"core:version": "1.2.0"}, "captures": [{"core:sample_start": 0, "core:header_bytes": 4}], "annotations": []})"), "header_bytes_unsupported"s));
        expect(eq(refusalOf(R"({"global": {"core:version": "1.2.0"}, "captures": [{"core:sample_start": 0, "core:global_index": 1000}, {"core:sample_start": 4096, "core:global_index": 5000}], "annotations": []})"), "global_index_regression"s));

        const sigmf::Limits tight{4U, 4U, sigmf::kMaxUnsortedEntries};
        expect(eq(refusalOf(R"({"global": {"core:version": "1.2.0"}, "captures": [{"core:sample_start": 0},{"core:sample_start": 1},{"core:sample_start": 2},{"core:sample_start": 3},{"core:sample_start": 4}], "annotations": []})", tight), "too_many_captures"s));
        expect(eq(refusalOf(R"({"global": {"core:version": "1.2.0"}, "captures": [{"core:sample_start": 0}], "annotations": [{"core:sample_start": 0},{"core:sample_start": 1},{"core:sample_start": 2},{"core:sample_start": 3},{"core:sample_start": 4}]})", tight), "too_many_annotations"s));
    };

    "unsorted arrays are repaired below the bound and refused above it"_test = [] {
        const auto unsortedCaptures = [](std::size_t count) {
            std::string body = "[";
            for (std::size_t i = 0UZ; i < count; ++i) {
                body.append(std::format(R"({}{{"core:sample_start": {}}})", i == 0UZ ? "" : ", ", count - i));
            }
            body.append("]");
            return documentWithCaptures(body);
        };

        sigmf::ParseCounters repaired;
        auto                 sorted = sigmf::parse(unsortedCaptures(sigmf::kMaxUnsortedEntries), sigmf::Limits{}, repaired);
        expect(sorted.has_value());
        expect(eq(repaired.nCapturesSorted, std::uint64_t{1U}));
        expect(std::ranges::is_sorted(sorted->captures, [](const auto& lhs, const auto& rhs) { return lhs.sampleStart < rhs.sampleStart; }));

        expect(eq(refusalOf(unsortedCaptures(sigmf::kMaxUnsortedEntries + 1UZ)), "captures_unsorted"s)) << "a producer emitting thousands out of order is malfunctioning, not sloppy";

        std::string ascending = "[";
        for (std::size_t i = 0UZ; i < sigmf::kMaxUnsortedEntries + 64UZ; ++i) {
            ascending.append(std::format(R"({}{{"core:sample_start": {}}})", i == 0UZ ? "" : ", ", i));
        }
        ascending.append("]");
        sigmf::ParseCounters untouched;
        expect(sigmf::parse(documentWithCaptures(ascending), sigmf::Limits{}, untouched).has_value());
        expect(eq(untouched.nCapturesSorted, std::uint64_t{0U})) << "a sorted array of any size passes untouched";
    };
};

const suite<"SigMF JSON layer"> _json = [] {
    "the parser refuses a malformed document by kind"_test = [] {
        expect(eq(parseRefusal(R"({"a": 1,})"), "trailing_comma"s));
        expect(eq(parseRefusal(R"({"a": 1, "a": 2})"), "duplicate_key"s));
        expect(eq(parseRefusal("{\"a\": \"\xFF\"}"), "invalid_utf8"s));

        std::string deep(json::kMaxDepth + 1UZ, '[');
        deep.append("1");
        deep.append(json::kMaxDepth + 1UZ, ']');
        expect(eq(parseRefusal(deep), "nesting_too_deep"s));

        std::string atLimit(json::kMaxDepth, '[');
        atLimit.append("1");
        atLimit.append(json::kMaxDepth, ']');
        expect(eq(parseRefusal(atLimit), "ok"s)) << "sixty-four levels are legal";
    };

    "a refusal names the offending byte"_test = [] {
        const auto document = json::parse("{\n  \"a\": 1,\n  \"a\": 2\n}");
        expect(!document.has_value());
        expect(eq(document.error().message, "duplicate_key"s));
        expect(eq(document.error().detail, "a"s)) << "the refusal names the key";
        expect(eq(document.error().line, 3UZ));
        expect(eq(document.error().column, 3UZ));
    };

    "non-ASCII text survives, and an escape resolves to UTF-8"_test = [] {
        const auto document = json::parse(R"({"core:author": "René Maßmann", "core:license": "Björn"})");
        expect(document.has_value());
        const json::Value* author = document->find("core:author");
        expect(author != nullptr);
        expect(eq(author->str(), "René Maßmann"s)) << "the escape is resolved to UTF-8";
        expect(eq(json::write(*document), "{\n  \"core:author\": \"René Maßmann\",\n  \"core:license\": \"Björn\"\n}\n"s)) << "and is never re-escaped";
    };

    "verbatim carriage round-trips"_test = [] {
        constexpr std::string_view kCarried = R"({
  "global": {
    "core:datatype": "cf32_le",
    "core:version": "1.2.0",
    "antenna:gain": 12.5,
    "capture_details:source_file": "a.bin",
    "core:extensions": [
      {
        "name": "antenna",
        "version": "1.0.0",
        "optional": false
      }
    ],
    "core:geolocation": {
      "type": "Point",
      "coordinates": [
        -71.5,
        42.3
      ]
    },
    "vendor:nested": {
      "one": {
        "two": {
          "three": 3
        }
      }
    }
  },
  "captures": [
    {
      "core:sample_start": 0
    }
  ],
  "annotations": []
}
)"sv;

        sigmf::ParseCounters counters;
        const auto           parsed = sigmf::parse(kCarried, sigmf::Limits{}, counters);
        expect(parsed.has_value());
        expect(eq(parsed->global.extra.size(), 5UZ)) << "every unconsumed member is carried, and nothing else";
        expect(parsed->global.extra.contains("core:extensions")) << "the extensions array travels with the fields it declares";
        expect(parsed->global.extra.contains("core:geolocation"));

        const auto rewritten = sigmf::write(*parsed);
        expect(rewritten.has_value());
        expect(eq(*rewritten, std::string(kCarried))) << "the carried members are re-emitted byte-identically";

        const std::string extras = json::write(parsed->global.extra);
        const auto        again  = json::parse(extras);
        expect(again.has_value());
        expect(*again == parsed->global.extra) << "a carriage document read back by the same parser is exact";

        for (const auto key : sigmf::kGlobalKnownKeys) {
            expect(!parsed->global.extra.contains(key)) << std::format("{} is read into a field and never carried", key);
        }
        expect(std::ranges::equal(sigmf::kCaptureKnownKeys, sigmf::detail::kCaptureKnownKeys));
        expect(std::ranges::equal(sigmf::kAnnotationKnownKeys, sigmf::detail::kAnnotationKnownKeys));
    };
};

/// The document `text` names, read for editing. A refusal fails the calling test.
[[nodiscard]] json::Value editable(std::string_view text) {
    auto document = sigmf::readDocument(text);
    expect(fatal(document.has_value())) << text;
    return std::move(*document);
}

/// The `core:sample_start` of each annotation of `document`, in document order.
[[nodiscard]] std::vector<std::uint64_t> annotationStarts(const json::Value& document) {
    std::vector<std::uint64_t> starts;
    const json::Value*         annotations = document.find("annotations");
    for (std::size_t i = 0UZ; annotations != nullptr && i < annotations->size(); ++i) {
        starts.push_back(annotations->at(i).find("core:sample_start")->number().magnitude);
    }
    return starts;
}

const suite<"SigMF document editing"> _editing = [] {
    "an edit keeps every foreign key where it stood"_test = [] {
        constexpr std::string_view kInput = R"({"global": {"z:a": 1, "core:datatype": "cf32_le", "y:b": 2, "core:sample_rate": 1000}, "captures": [], "annotations": []})";
        sigmf::Global              facts;
        facts.datatype   = "ci16_le";
        facts.sampleRate = 2e6;
        facts.recorder   = "r";

        json::Value document = editable(kInput);
        expect(fatal(sigmf::setGlobal(document, facts).has_value()));
        const std::string edited = json::write(document);
        expect(eq(edited, json::write(editable(R"({"global": {"z:a": 1, "core:datatype": "ci16_le", "y:b": 2, "core:sample_rate": 2e6, "core:recorder": "r"}, "captures": [], "annotations": []})")))) << "two values replaced in place, and the new key appended last";
        expect(edited.find("\"core:sample_rate\": 2e+06") != std::string::npos) << "the rate is written in the writer's one spelling";

        sigmf::ParseCounters counters;
        auto                 typed = sigmf::parse(kInput, sigmf::Limits{}, counters);
        expect(fatal(typed.has_value()));
        typed->global.datatype   = facts.datatype;
        typed->global.sampleRate = facts.sampleRate;
        typed->global.recorder   = facts.recorder;
        const auto rewritten     = sigmf::write(*typed);
        expect(fatal(rewritten.has_value()));
        expect(neq(edited, *rewritten)) << "the typed path is not an edit";
        expect(rewritten->find("\"core:datatype\"") < rewritten->find("\"z:a\"")) << "the typed path puts core keys first";
        expect(edited.find("\"z:a\"") < edited.find("\"core:datatype\"")) << "the edit does not";
    };

    "an edit keeps annotations unsorted and foreign"_test = [] {
        constexpr std::string_view kInput    = R"({"global": {"core:version": "1.2.0"}, "captures": [{"core:sample_start": 0}], "annotations": [{"core:sample_start": 500}, {"core:sample_start": 100, "other:tool": 1}, {"core:sample_start": 300, "test:owner": "me"}]})";
        const auto                 ownedByMe = [](const json::Value& entry) {
            const json::Value* owner = entry.find("test:owner");
            return owner != nullptr && owner->isString() && owner->str() == "me";
        };
        sigmf::Annotation mine;
        mine.sampleStart = 50U;
        mine.extra.append("test:owner", json::Value::fromString("me"));

        json::Value document = editable(kInput);
        const auto  removed  = sigmf::replaceAnnotations(document, ownedByMe, std::span<const sigmf::Annotation>(&mine, 1UZ));
        expect(fatal(removed.has_value()));
        expect(eq(*removed, 1UZ));
        expect(annotationStarts(document) == std::vector<std::uint64_t>{500U, 100U, 50U}) << "the foreign entries keep their order and the replacement follows";
        expect(document.find("annotations")->at(1UZ).contains("other:tool"));

        sigmf::ParseCounters counters;
        const auto           typed = sigmf::parse(kInput, sigmf::Limits{}, counters);
        expect(fatal(typed.has_value()));
        expect(eq(typed->annotations.front().sampleStart, std::uint64_t{100U})) << "the typed path sorts";
    };

    "a document the reader refuses is never edited"_test = [] {
        const auto codeOf = [](std::string_view text) {
            const auto document = sigmf::readDocument(text);
            return document ? "ok"s : document.error().code;
        };
        expect(eq(codeOf(R"({"global": {"a:b": 1, "a:b": 2}})"), "duplicate_key"s));
        expect(eq(codeOf(R"({"global": [], "captures": []})"), "missing_global"s));
        expect(eq(codeOf(R"({"global": {}, "captures": {}})"), "missing_captures"s));
        expect(eq(codeOf(R"({"global": {}, "captures": [], "annotations": 3})"), "meta_unparsable"s));
        expect(eq(codeOf(R"([{"global": {}}])"), "meta_not_object"s));
        expect(eq(codeOf(R"({"other": 1})"), "ok"s)) << "an absent member is not a refusal";
        expect(!editable(R"({"other": 1})").contains("global")) << "and stays absent";
        expect(eq(json::write(sigmf::newDocument()), json::write(editable(R"({"global": {}, "captures": [], "annotations": []})"))));
    };

    "a refused set leaves the document as it was"_test = [] {
        const json::Value original = editable(R"({"global": {"core:datatype": "cf32_le", "x:y": 1}, "captures": [{"core:sample_start": 0, "x:z": 2}], "annotations": [{"core:sample_start": 4}]})");

        sigmf::Global global;
        global.datatype      = "ci16_le";
        global.sampleRate    = std::numeric_limits<double>::quiet_NaN();
        json::Value document = original;
        const auto  refused  = sigmf::setGlobal(document, global);
        expect(!refused.has_value());
        expect(eq(refused.error().code, "non_finite_number"s));
        expect(document == original) << "the datatype stated beside the bad rate is not written";

        sigmf::Capture capture;
        capture.sampleStart = 8U;
        capture.frequency   = std::numeric_limits<double>::infinity();
        expect(eq(sigmf::setCapture(document, 0UZ, capture).error().code, "non_finite_number"s));
        expect(document == original);

        sigmf::Annotation annotation;
        annotation.freqUpper = std::numeric_limits<double>::infinity();
        expect(eq(sigmf::replaceAnnotations(document, [](const json::Value&) { return true; }, std::span<const sigmf::Annotation>(&annotation, 1UZ)).error().code, "non_finite_number"s));
        expect(document == original) << "no annotation is removed when the replacement is refused";
    };

    "a capture is set at its place or appended"_test = [] {
        json::Value    document = editable(R"({"global": {}, "captures": [], "annotations": []})");
        sigmf::Capture first;
        first.frequency = 100e6;
        expect(sigmf::setCapture(document, 0UZ, first).has_value());
        expect(eq(document.find("captures")->size(), 1UZ)) << "index 0 of an empty array appends one segment";

        const auto past = sigmf::setCapture(document, 2UZ, first);
        expect(!past.has_value());
        expect(eq(past.error().code, "capture_index"s)) << "an index past the count is refused";
        expect(eq(document.find("captures")->size(), 1UZ));

        json::Value       two    = editable(R"({"global": {}, "captures": [{"core:sample_start": 0, "x:keep": 1, "core:frequency": 5}, {"core:sample_start": 16, "x:other": 2}]})");
        const json::Value second = two.find("captures")->at(1UZ);
        sigmf::Capture    edit;
        edit.frequency = 7.0;
        edit.datetime  = "2026-08-26T12:00:00.000000Z";
        expect(sigmf::setCapture(two, 0UZ, edit).has_value());
        const json::Value& edited = two.find("captures")->at(0UZ);
        expect(eq(edited.size(), 4UZ));
        expect(eq(edited.keyAt(1UZ), "x:keep"s)) << "the foreign key keeps its place";
        expect(eq(edited.keyAt(2UZ), "core:frequency"s));
        expect(eq(edited.valueAt(2UZ).number().real, 7.0));
        expect(eq(edited.keyAt(3UZ), "core:datetime"s)) << "a new key is appended";
        expect(two.find("captures")->at(1UZ) == second) << "the second segment is untouched";

        json::Value bare = editable(R"({"global": {}})");
        expect(sigmf::setCapture(bare, 0UZ, first).has_value());
        expect(eq(bare.keyAt(1UZ), "captures"s)) << "an absent array is appended";
    };

    "an edit that states no start leaves every segment where it was"_test = [] {
        json::Value    document = editable(R"({"global": {}, "captures": [{"core:sample_start": 0}, {"core:sample_start": 16, "x:keep": 1}]})");
        sigmf::Capture frequencyOnly;
        frequencyOnly.frequency = 7.0;
        expect(sigmf::setCapture(document, 1UZ, frequencyOnly).has_value());

        sigmf::ParseCounters counters;
        const auto           segment = sigmf::toCapture(document.find("captures")->at(1UZ), counters);
        expect(fatal(segment.has_value()));
        expect(eq(segment->sampleStart, 16U)) << "the segment keeps its own start";
        expect(segment->frequency == frequencyOnly.frequency) << "and takes the frequency";
        const auto first = sigmf::toCapture(document.find("captures")->at(0UZ), counters);
        expect(fatal(first.has_value()));
        expect(eq(first->sampleStart, 0U)) << "the other segment is untouched";

        expect(sigmf::setCapture(document, 1UZ, frequencyOnly, 24U).has_value());
        const auto moved = sigmf::toCapture(document.find("captures")->at(1UZ), counters);
        expect(fatal(moved.has_value()));
        expect(eq(moved->sampleStart, 24U)) << "a start that is given moves the segment";

        expect(sigmf::setCapture(document, 2UZ, frequencyOnly, 40U).has_value());
        const auto appended = sigmf::toCapture(document.find("captures")->at(2UZ), counters);
        expect(fatal(appended.has_value()));
        expect(eq(appended->sampleStart, 40U)) << "a given start is the start of an appended segment";
    };

    "an edited document reads back as its facts"_test = [] {
        constexpr std::uint64_t kBeyondDouble = (std::uint64_t{1U} << 53U) + 1U;
        json::Value             document      = editable(R"({"global": {"core:version": "1.2.6"}, "captures": [{"core:sample_start": 0}], "annotations": []})");
        sigmf::Global           global;
        global.datatype   = "cf32_le";
        global.sampleRate = 2400000.5;
        sigmf::Capture edited;
        edited.sampleStart = kBeyondDouble;
        sigmf::Capture appended;
        appended.sampleStart = kBeyondDouble + 2U;
        expect(sigmf::setGlobal(document, global).has_value());
        expect(sigmf::setCapture(document, 0UZ, edited, edited.sampleStart).has_value());
        expect(sigmf::setCapture(document, 1UZ, appended).has_value());

        const auto reread = json::parse(json::write(document));
        expect(fatal(reread.has_value()));
        sigmf::ParseCounters counters;
        const auto           facts = sigmf::toMetadata(*reread, sigmf::Limits{}, counters);
        expect(fatal(facts.has_value()));
        expect(eq(facts->global.datatype, global.datatype));
        expect(facts->global.sampleRate == global.sampleRate);
        expect(fatal(eq(facts->captures.size(), 2UZ)));
        expect(eq(facts->captures[0].sampleStart, edited.sampleStart)) << "a set index never passes through a double";
        expect(eq(facts->captures[1].sampleStart, appended.sampleStart)) << "nor does an appended one";
    };

    "a declaration is added once and keeps foreign entries"_test = [] {
        json::Value document = editable(R"({"global": {"core:extensions": [{"name": "antenna", "version": "1.0.0", "optional": false}], "cap:x": 1}, "captures": [], "annotations": []})");
        expect(sigmf::undeclaredNamespaces(document) == std::vector<std::string>{"cap"});

        json::Value& global = *document.find("global");
        expect(sigmf::declareExtension(global, "cap", "1.0.0", true).value_or(false)) << "the first declaration adds an entry";
        expect(!sigmf::declareExtension(global, "cap", "1.0.0", true).value_or(true)) << "the second adds nothing";
        const json::Value& declared = *global.find("core:extensions");
        expect(fatal(eq(declared.size(), 2UZ)));
        expect(eq(declared.at(0UZ).find("name")->str(), "antenna"s));
        expect(eq(declared.at(1UZ).find("name")->str(), "cap"s)) << "the new entry follows the foreign one";
        expect(declared.at(1UZ).find("optional")->boolValue());
        expect(sigmf::declaresExtension(global, "cap"));
        expect(sigmf::undeclaredNamespaces(document).empty());

        expect(sigmf::withdrawExtension(global, "cap").value_or(false));
        expect(eq(global.find("core:extensions")->size(), 1UZ));
        expect(eq(global.find("core:extensions")->at(0UZ).find("name")->str(), "antenna"s)) << "withdrawing keeps the foreign entry";
        expect(sigmf::withdrawExtension(global, "antenna").value_or(false));
        expect(!global.contains("core:extensions")) << "an emptied list is removed";

        json::Value notAList = editable(R"({"global": {"core:extensions": 3}})");
        expect(eq(sigmf::declareExtension(*notAList.find("global"), "cap", "1.0.0", true).error().code, "meta_unparsable"s));

        const json::Value spread = editable(R"({"global": {"b:1": 0, "core:x": 0, "plain": 0}, "captures": [{"core:sample_start": 0, "a:1": 0, "b:2": 0}], "annotations": [{"core:sample_start": 0, "c:1": 0}]})");
        expect(sigmf::undeclaredNamespaces(spread) == std::vector<std::string>{"b", "a", "c"}) << "global first, then captures, then annotations, each namespace once";
    };
};

const suite<"SigMF recording paths"> _paths = [] {
    "either half names one recording"_test = [] {
        const std::filesystem::path directory = "d";
        const auto                  fromBase  = sigmf::resolvePair("d/x");
        const auto                  fromMeta  = sigmf::resolvePair("d/x.sigmf-meta");
        const auto                  fromData  = sigmf::resolvePair("d/x.sigmf-data");
        expect(fatal(fromBase.has_value() && fromMeta.has_value() && fromData.has_value()));
        for (const auto* paths : {&*fromBase, &*fromMeta, &*fromData}) {
            expect(paths->metadata == directory / "x.sigmf-meta");
            expect(paths->dataset == directory / "x.sigmf-data");
        }
        expect(fromBase->named == sigmf::NamedHalf::base);
        expect(fromMeta->named == sigmf::NamedHalf::metadata);
        expect(fromData->named == sigmf::NamedHalf::dataset);

        expect(eq(sigmf::resolvePair("d/x.sigmf").error().code, "archive_unsupported"s));
        expect(eq(sigmf::resolvePair("").error().code, "no_file_name"s));
    };

    "core:dataset names a file beside its document"_test = [] {
        const std::filesystem::path metadata = std::filesystem::path("d") / "x.sigmf-meta";
        sigmf::Global               global;
        expect(sigmf::datasetPath(metadata, global).value_or("") == std::filesystem::path("d") / "x.sigmf-data") << "absent, the dataset follows the convention";

        global.dataset = "y.cs16";
        expect(sigmf::datasetPath(metadata, global).value_or("") == std::filesystem::path("d") / "y.cs16") << "a stated name sits beside the document";

        for (const std::string_view outside : {"../y"sv, "a/y"sv, "/y"sv, ""sv, "."sv, ".."sv, "a\\y"sv}) {
            global.dataset    = std::string(outside);
            const auto result = sigmf::datasetPath(metadata, global);
            expect(!result.has_value()) << outside;
            expect(eq(result ? ""s : result.error().code, "dataset_not_local"s)) << outside;
        }

        global.dataset      = "y.cs16";
        global.metadataOnly = true;
        expect(eq(sigmf::datasetPath(metadata, global).error().code, "metadata_only"s));
    };
};

const suite<"SigMF sample codec"> _codec = [] {
    "the datatype alphabet, counted and exhaustive"_test = [] {
        std::vector<std::string> spellings;
        for (const std::string_view domain : {"r"sv, "c"sv}) {
            for (const std::string_view base : {"f32"sv, "f64"sv, "i8"sv, "i16"sv, "i32"sv, "u8"sv, "u16"sv, "u32"sv}) {
                if (base == "i8" || base == "u8") {
                    spellings.push_back(std::format("{}{}", domain, base));
                    continue;
                }
                spellings.push_back(std::format("{}{}_le", domain, base));
                spellings.push_back(std::format("{}{}_be", domain, base));
            }
        }
        expect(eq(spellings.size(), 28UZ)) << "two domains, eight base types, an endianness suffix above eight bits";

        std::size_t accepted   = 0UZ;
        std::size_t writeLegal = 0UZ;
        for (const std::string& spelling : spellings) {
            const auto parsed = sigmf::parseDatatype(spelling);
            expect(parsed.has_value()) << spelling << " is in the grammar and is read";
            if (parsed) {
                ++accepted;
                if (sigmf::isWriteLegal(*parsed)) {
                    ++writeLegal;
                    expect(eq(sigmf::spellDatatype(*parsed), spelling)) << spelling;
                }
            }
        }
        expect(eq(accepted, 28UZ)) << "the whole spelled grammar is read, with nothing left refused";
        expect(eq(writeLegal, 16UZ));

        expect(eq(sigmf::canonicalDatatypeFor<std::uint8_t>(), "ru8"sv));
        expect(eq(sigmf::canonicalDatatypeFor<std::int16_t>(), "ri16_le"sv));
        expect(eq(sigmf::canonicalDatatypeFor<std::int32_t>(), "ri32_le"sv));
        expect(eq(sigmf::canonicalDatatypeFor<float>(), "rf32_le"sv));
        expect(eq(sigmf::canonicalDatatypeFor<std::complex<float>>(), "cf32_le"sv));

        // The published schema's validation pattern accepts an endianness suffix on an 8-bit spelling
        // although its own ABNF derives none. A suffix that cannot reorder a single byte is read as
        // the no-op it is, and is dropped on the way back out.
        for (const std::string_view tolerated : {"ri8_le"sv, "cu8_be"sv}) {
            const auto parsed = sigmf::parseDatatype(tolerated);
            expect(parsed.has_value()) << tolerated;
            expect(eq(parsed->bytesPerComponent(), 1UZ)) << tolerated;
            expect(eq(sigmf::spellDatatype(*parsed), std::string(tolerated.substr(0UZ, 3UZ)))) << tolerated;
        }

        // The 64-bit integers and the 16-bit float are not productions of the dataset-format grammar. They are refused
        // for the same reason as any unknown spelling, not by a name of their own.
        for (const std::string_view outside : {"ri64_le"sv, "ri64_be"sv, "ci64_le"sv, "cu64_le"sv, "ru64_be"sv, "cu64_be"sv, "rf16_le"sv, "cf16_be"sv, "rf16"sv}) {
            const auto parsed = sigmf::parseDatatype(outside);
            expect(!parsed.has_value()) << outside;
            expect(eq(parsed.error(), "datatype_unparsable"s)) << outside;
        }

        for (const std::string_view malformed : {"cf8"sv, "cf32"sv, "ci16"sv, "cx32_le"sv, "cf32_me"sv, "rf128_le"sv, "f32_le"sv, ""sv}) {
            const auto parsed = sigmf::parseDatatype(malformed);
            expect(!parsed.has_value()) << malformed;
            expect(eq(parsed.error(), "datatype_unparsable"s)) << malformed;
        }
    };

    "the scaling tables, exactly"_test = [] {
        const auto toBytes = [](std::string_view spelling, std::span<const std::complex<float>> samples, std::uint64_t& clipped) {
            const auto datatype = sigmf::parseDatatype(spelling);
            expect(datatype.has_value());
            const auto encode = sigmf::selectEncoder<float>(*datatype, sigmf::Scaling::Unit);
            expect(encode.has_value());
            std::vector<std::byte> out(samples.size() * datatype->bytesPerSample());
            clipped = (*encode)(reinterpret_cast<const float*>(samples.data()), out.data(), samples.size() * 2UZ);
            return out;
        };

        std::uint64_t clippedI16 = 0U;
        const auto    bytesI16   = toBytes("ci16_le", kAnchorSamples, clippedI16);
        expect(eq(bytesI16.size(), 32UZ));
        expect(eq(hexOf(bytesI16), "00000000FF7F00000000FF7F00800000000000800040004000C00040002000A0"s));
        expect(eq(clippedI16, std::uint64_t{2U})) << "+1.0 is not representable at either width";

        std::uint64_t clippedU8 = 0U;
        const auto    bytesU8   = toBytes("cu8", kAnchorSamples, clippedU8);
        expect(eq(bytesU8.size(), 16UZ));
        expect(eq(hexOf(bytesU8), "8080FF8080FF00808000C0C040C0A020"s));
        expect(eq(clippedU8, std::uint64_t{2U}));

        const auto decodeBack = [](std::string_view spelling, std::span<const std::byte> bytes, std::size_t sampleCount) {
            const auto datatype = sigmf::parseDatatype(spelling);
            expect(datatype.has_value());
            const auto decode = sigmf::selectDecoder<float>(*datatype, sigmf::Scaling::Unit);
            expect(decode.has_value());
            std::vector<std::complex<float>> out(sampleCount);
            std::ignore = (*decode)(bytes.data(), reinterpret_cast<float*>(out.data()), sampleCount * 2UZ);
            return out;
        };

        const auto fromI16 = decodeBack("ci16_le", bytesI16, kAnchorSamples.size());
        expect(eq(fromI16[3].real(), -1.0f)) << "-1.0 returns exactly";
        expect(eq(fromI16[1].real(), 0.999969482421875f)) << "+1.0 returns 32767/32768";
        expect(eq(fromI16[5].real(), 0.5f));
        expect(eq(fromI16[7].imag(), -0.75f));

        const auto fromU8 = decodeBack("cu8", bytesU8, kAnchorSamples.size());
        expect(eq(fromU8[1].real(), 0.9921875f)) << "+1.0 returns 127/128";
        expect(eq(fromU8[3].real(), -1.0f));
        expect(eq(fromU8[7].real(), 0.25f));
        expect(eq(fromU8[7].imag(), -0.75f));

        // Round half away from zero. The pin makes a later change to std::lrint break the test instead of the data.
        const auto               datatype = sigmf::parseDatatype("ri16_le");
        const auto               encode   = sigmf::selectEncoder<float>(*datatype, sigmf::Scaling::Unit);
        std::array<float, 2>     half{0.5f / 32768.0f, -0.5f / 32768.0f};
        std::array<std::byte, 4> encoded{};
        std::ignore = (*encode)(half.data(), encoded.data(), half.size());
        std::array<std::int16_t, 2> values{};
        std::memcpy(values.data(), encoded.data(), encoded.size());
        expect(eq(values[0], std::int16_t{1}));
        expect(eq(values[1], std::int16_t{-1}));
    };

    "a big-endian dataset is one swap in the same pass"_test = [] {
        const auto little = sigmf::parseDatatype("ri16_le");
        const auto big    = sigmf::parseDatatype("ri16_be");
        expect(little.has_value() && big.has_value());
        const auto decodeLittle = sigmf::selectDecoder<float>(*little, sigmf::Scaling::Unit);
        const auto decodeBig    = sigmf::selectDecoder<float>(*big, sigmf::Scaling::Unit);
        expect(decodeLittle.has_value() && decodeBig.has_value());

        const std::array<std::byte, 4> littleBytes{std::byte{0x00}, std::byte{0x40}, std::byte{0x00}, std::byte{0xC0}};
        const std::array<std::byte, 4> bigBytes{std::byte{0x40}, std::byte{0x00}, std::byte{0xC0}, std::byte{0x00}};
        std::array<float, 2>           fromLittle{};
        std::array<float, 2>           fromBig{};
        std::ignore = (*decodeLittle)(littleBytes.data(), fromLittle.data(), fromLittle.size());
        std::ignore = (*decodeBig)(bigBytes.data(), fromBig.data(), fromBig.size());
        expect(eq(fromLittle[0], 0.5f));
        expect(eq(fromLittle[1], -0.5f));
        expect(std::ranges::equal(fromLittle, fromBig)) << "read accepts both byte orders";
    };

    "an integer pair of another width or signedness is refused by name"_test = [] {
        const auto sixteen = sigmf::parseDatatype("ri16_le");
        expect(sixteen.has_value());
        const auto wrongWidth = sigmf::selectDecoder<std::int32_t>(*sixteen, sigmf::Scaling::Unit);
        expect(!wrongWidth.has_value());
        expect(eq(wrongWidth.error(), "integer_width"s));

        const auto unsignedEight = sigmf::parseDatatype("ru8");
        expect(unsignedEight.has_value());
        expect(sigmf::selectDecoder<std::uint8_t>(*unsignedEight, sigmf::Scaling::Unit).has_value());
        expect(!sigmf::selectDecoder<std::int16_t>(*unsignedEight, sigmf::Scaling::Unit).has_value());
    };

    "the raw scaling passes the container's own numbers"_test = [] {
        const auto datatype = sigmf::parseDatatype("ri16_le");
        expect(datatype.has_value());
        const auto decode = sigmf::selectDecoder<float>(*datatype, sigmf::Scaling::Raw);
        expect(decode.has_value());
        const std::array<std::byte, 4> bytes{std::byte{0x00}, std::byte{0x40}, std::byte{0x00}, std::byte{0xC0}};
        std::array<float, 2>           out{};
        std::ignore = (*decode)(bytes.data(), out.data(), out.size());
        expect(eq(out[0], 16384.0f));
        expect(eq(out[1], -16384.0f));
    };
};

const suite<"SigMF derived quantities"> _derived = [] {
    "the timestamp profile, both directions"_test = [] {
        expect(sigmf::parseDatetimeNs("2026-08-26T12:00:00.000000Z").value_or(0U) == 1787745600000000000ULL);
        expect(eq(sigmf::formatDatetimeNs(1787745600000000000ULL), "2026-08-26T12:00:00.000000Z"s));
        expect(sigmf::parseDatetimeNs("1970-01-01T00:00:00Z").value_or(1U) == 0U) << "the fractional part is optional on read";
        expect(sigmf::parseDatetimeNs("2026-08-26T12:00:00.123456789Z").value_or(0U) == 1787745600123456789ULL);
        expect(sigmf::parseDatetimeNs("2026-08-26T12:00:00.123456789012Z").value_or(0U) == 1787745600123456789ULL) << "the ABNF bounds the fractional part at one digit and not above; a surplus truncates to nanoseconds";
        expect(sigmf::parseDatetimeNs("2026-08-26T12:00:00.5Z").value_or(0U) == 1787745600500000000ULL) << "one digit is enough";
        expect(!sigmf::parseDatetimeNs("2026-08-26T12:00:00.Z").has_value()) << "and the point without a digit is not";
        expect(!sigmf::parseDatetimeNs("2026-08-26T12:00:00.12345678x012Z").has_value()) << "every character past the point is still a digit";
        expect(!sigmf::parseDatetimeNs("2026-08-26T12:00:00").has_value()) << "the trailing Z is mandatory";
        expect(!sigmf::parseDatetimeNs("2026-08-26 12:00:00Z").has_value());
    };

    "a datetime refuses a day its month does not have"_test = [] {
        expect(!sigmf::parseDatetimeNs("2026-02-29T00:00:00Z").has_value()) << "2026 is not a leap year";
        expect(!sigmf::parseDatetimeNs("2026-02-30T00:00:00Z").has_value()) << "February never has 30 days";
        expect(!sigmf::parseDatetimeNs("2026-04-31T00:00:00Z").has_value()) << "April has 30 days";
        expect(!sigmf::parseDatetimeNs("1900-02-29T00:00:00Z").has_value()) << "a century year is a leap year only when divisible by 400";
        expect(!sigmf::parseDatetimeNs("2100-02-29T00:00:00Z").has_value()) << "the century rule holds after the epoch too";
        expect(sigmf::parseDatetimeNs("2024-02-29T00:00:00Z").has_value()) << "a year divisible by 4 is a leap year";
        expect(sigmf::parseDatetimeNs("2000-02-29T00:00:00Z").has_value()) << "a year divisible by 400 is a leap year";
        expect(sigmf::parseDatetimeNs("2026-04-30T00:00:00Z").has_value()) << "the last day of a 30-day month reads";
        expect(sigmf::parseDatetimeNs("2026-12-31T23:59:59Z").has_value()) << "the last day of a 31-day month reads";
        const auto lastOfFebruary = sigmf::parseDatetimeNs("2024-02-29T00:00:00Z").value_or(0U);
        const auto firstOfMarch   = sigmf::parseDatetimeNs("2024-03-01T00:00:00Z").value_or(0U);
        expect(firstOfMarch - lastOfFebruary == 86400ULL * 1000000000ULL) << "a leap day is its own day";
    };
};

} // namespace

int main() { /* not needed for UT */ }
