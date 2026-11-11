#ifndef GNURADIO_ALGORITHM_SIGMF_DOCUMENT_HPP
#define GNURADIO_ALGORITHM_SIGMF_DOCUMENT_HPP

#include <gnuradio-4.0/algorithm/sigmf/Json.hpp>
#include <gnuradio-4.0/algorithm/sigmf/SigMfMetadata.hpp>

#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

/**
 * @brief Edits a SigMF metadata document held as its JSON tree.
 *
 * Each call sets the fields it states and touches no other member. A key already present keeps its
 * position. A new key is appended to its object. Nothing is sorted, and a member the specification
 * does not name stays where it stood. On a refusal the document is as it was. None of these
 * functions reads or writes a file.
 */
namespace gr::sigmf {

namespace detail {

inline void setStated(json::Value& object, std::string_view key, const std::optional<std::string>& text) {
    if (text) {
        object.set(key, json::Value::fromString(*text));
    }
}

inline void setStated(json::Value& object, std::string_view key, const std::optional<std::uint64_t>& number) {
    if (number) {
        object.set(key, json::Value::fromUnsigned(*number));
    }
}

inline void setStated(json::Value& object, std::string_view key, const std::optional<double>& number) {
    if (number) {
        object.set(key, json::Value::fromDouble(*number));
    }
}

inline void setStated(json::Value& object, std::string_view key, const std::optional<bool>& state) {
    if (state) {
        object.set(key, json::Value::fromBool(*state));
    }
}

/// Set each member of `extra` on `object`, in `extra`'s order.
inline void setMembers(json::Value& object, const json::Value& extra) {
    for (std::size_t i = 0UZ; i < extra.size(); ++i) {
        object.set(extra.keyAt(i), extra.valueAt(i));
    }
}

/// The text before the first colon of `key`, or an empty view when the key has no colon.
[[nodiscard]] inline std::string_view namespaceOf(std::string_view key) noexcept {
    const std::size_t colon = key.find(':');
    return colon == std::string_view::npos ? std::string_view{} : key.substr(0UZ, colon);
}

/// True when `entry` is a `core:extensions` entry whose `name` is `name`.
[[nodiscard]] inline bool namesExtension(const json::Value& entry, std::string_view name) {
    const json::Value* stated = entry.isObject() ? entry.find("name") : nullptr;
    return stated != nullptr && stated->isString() && stated->str() == name;
}

/// The `core:extensions` member of a global object, after checking the shapes the three extension calls need.
[[nodiscard]] inline std::expected<json::Value*, Error> extensionsOf(json::Value& global) {
    if (!global.isObject()) {
        return std::unexpected(Error{"meta_unparsable", "the global value is not an object"});
    }
    json::Value* declared = global.find("core:extensions");
    if (declared != nullptr && !declared->isArray()) {
        return std::unexpected(Error{"meta_unparsable", "'core:extensions' is not an array"});
    }
    return declared;
}

/// The member `key` of `document`, appended as `fresh` when absent.
[[nodiscard]] inline json::Value& memberOrAppend(json::Value& document, std::string_view key, json::Value fresh) {
    if (json::Value* present = document.find(key); present != nullptr) {
        return *present;
    }
    document.append(std::string(key), std::move(fresh));
    return document.valueAt(document.size() - 1UZ);
}

} // namespace detail

/**
 * @brief Parse a document for editing. Nothing is sorted, nothing is dropped, and an absent member stays absent.
 *
 * Refuses what `parse` refuses about the JSON itself, a top-level value that is not an object
 * (`meta_not_object`), a `global` that is not an object (`missing_global`), a `captures` that is not
 * an array (`missing_captures`) and an `annotations` that is not an array (`meta_unparsable`).
 */
[[nodiscard]] inline std::expected<json::Value, Error> readDocument(std::string_view text) {
    auto tree = json::parse(text);
    if (!tree) {
        return std::unexpected(detail::fromParseError(tree.error()));
    }
    if (!tree->isObject()) {
        return std::unexpected(Error{"meta_not_object", "the top-level value is not an object"});
    }
    if (const json::Value* global = tree->find("global"); global != nullptr && !global->isObject()) {
        return std::unexpected(Error{"missing_global", "'global' is not an object"});
    }
    if (const json::Value* captures = tree->find("captures"); captures != nullptr && !captures->isArray()) {
        return std::unexpected(Error{"missing_captures", "'captures' is not an array"});
    }
    if (const json::Value* annotations = tree->find("annotations"); annotations != nullptr && !annotations->isArray()) {
        return std::unexpected(Error{"meta_unparsable", "'annotations' is not an array"});
    }
    return std::move(*tree);
}

/// An empty document: `{"global": {}, "captures": [], "annotations": []}`.
[[nodiscard]] inline json::Value newDocument() {
    json::Value document = json::Value::makeObject();
    document.append("global", json::Value::makeObject());
    document.append("captures", json::Value::makeArray());
    document.append("annotations", json::Value::makeArray());
    return document;
}

/**
 * @brief Set each global fact `facts` states.
 *
 * The datatype and the version are set when non-empty. Each engaged optional is set, `core:num_channels`
 * of 1 included. Each member of `facts.extra` is set. A `global` object is appended when absent.
 * Refuses a non-finite sample rate (`non_finite_number`) and a `global` that is not an object
 * (`missing_global`).
 */
[[nodiscard]] inline std::expected<void, Error> setGlobal(json::Value& document, const Global& facts) {
    if (!document.isObject()) {
        return std::unexpected(Error{"meta_not_object", "the top-level value is not an object"});
    }
    if (const json::Value* present = document.find("global"); present != nullptr && !present->isObject()) {
        return std::unexpected(Error{"missing_global", "'global' is not an object"});
    }
    if (auto refusal = detail::checkFinite(facts.sampleRate, "core:sample_rate"); refusal) {
        return std::unexpected(*refusal);
    }

    json::Value& global = detail::memberOrAppend(document, "global", json::Value::makeObject());
    if (!facts.datatype.empty()) {
        global.set("core:datatype", json::Value::fromString(facts.datatype));
    }
    if (!facts.version.empty()) {
        global.set("core:version", json::Value::fromString(facts.version));
    }
    detail::setStated(global, "core:sample_rate", facts.sampleRate);
    detail::setStated(global, "core:num_channels", facts.numChannels);
    detail::setStated(global, "core:offset", facts.offset);
    detail::setStated(global, "core:description", facts.description);
    detail::setStated(global, "core:author", facts.author);
    detail::setStated(global, "core:recorder", facts.recorder);
    detail::setStated(global, "core:hw", facts.hardware);
    detail::setStated(global, "core:license", facts.license);
    detail::setStated(global, "core:sha512", facts.sha512);
    detail::setStated(global, "core:dataset", facts.dataset);
    detail::setStated(global, "core:trailing_bytes", facts.trailingBytes);
    detail::setStated(global, "core:metadata_only", facts.metadataOnly);
    detail::setMembers(global, facts.extra);
    return {};
}

/**
 * @brief Set the capture segment at `index`, counted in document order.
 *
 * An existing segment gets each engaged optional of `facts` and each member of `facts.extra`. Its
 * `core:sample_start` changes only when `sampleStart` is given. A call that states only a frequency
 * leaves every `core:sample_start` as it was. `facts.sampleStart` is read only when a segment is
 * appended. An `index` equal to the segment count appends the entry `toJson(facts)` builds, which starts
 * at `sampleStart` when that is given. A `captures` array is appended when absent. Refuses an `index`
 * above the count (`capture_index`), a non-finite frequency (`non_finite_number`), a `captures` that is
 * not an array (`missing_captures`) and an entry at `index` that is not an object (`meta_unparsable`).
 */
[[nodiscard]] inline std::expected<void, Error> setCapture(json::Value& document, std::size_t index, const Capture& facts, std::optional<std::uint64_t> sampleStart = std::nullopt) {
    if (!document.isObject()) {
        return std::unexpected(Error{"meta_not_object", "the top-level value is not an object"});
    }
    const json::Value* present = document.find("captures");
    if (present != nullptr && !present->isArray()) {
        return std::unexpected(Error{"missing_captures", "'captures' is not an array"});
    }
    const std::size_t count = present == nullptr ? 0UZ : present->size();
    if (index > count) {
        return std::unexpected(Error{"capture_index", std::format("capture index {} is past the {} segments the document holds", index, count)});
    }
    if (index < count && !present->at(index).isObject()) {
        return std::unexpected(Error{"meta_unparsable", std::format("capture entry {} is not an object", index)});
    }
    if (auto refusal = detail::checkFinite(facts.frequency, "core:frequency"); refusal) {
        return std::unexpected(*refusal);
    }

    if (index == count) {
        Capture fresh = facts;
        if (sampleStart) {
            fresh.sampleStart = *sampleStart;
        }
        auto entry = toJson(fresh);
        if (!entry) {
            return std::unexpected(entry.error());
        }
        detail::memberOrAppend(document, "captures", json::Value::makeArray()).push(std::move(*entry));
        return {};
    }
    json::Value& entry = document.find("captures")->at(index);
    detail::setStated(entry, "core:sample_start", sampleStart);
    detail::setStated(entry, "core:global_index", facts.globalIndex);
    detail::setStated(entry, "core:header_bytes", facts.headerBytes);
    detail::setStated(entry, "core:frequency", facts.frequency);
    detail::setStated(entry, "core:datetime", facts.datetime);
    detail::setMembers(entry, facts.extra);
    return {};
}

/**
 * @brief Remove each annotation `owned` accepts, keep every other in its order, and append `replacement` in its order.
 *
 * Each appended entry is the one `toJson` builds. An `annotations` array is appended when absent and
 * `replacement` is not empty. Returns the number removed. Refuses a non-finite edge frequency
 * (`non_finite_number`) and an `annotations` that is not an array (`meta_unparsable`).
 */
template<std::predicate<const json::Value&> Owned>
[[nodiscard]] std::expected<std::size_t, Error> replaceAnnotations(json::Value& document, Owned owned, std::span<const Annotation> replacement) {
    if (!document.isObject()) {
        return std::unexpected(Error{"meta_not_object", "the top-level value is not an object"});
    }
    const json::Value* present = document.find("annotations");
    if (present != nullptr && !present->isArray()) {
        return std::unexpected(Error{"meta_unparsable", "'annotations' is not an array"});
    }
    std::vector<json::Value> entries;
    entries.reserve(replacement.size());
    for (const Annotation& annotation : replacement) {
        auto entry = toJson(annotation);
        if (!entry) {
            return std::unexpected(entry.error());
        }
        entries.push_back(std::move(*entry));
    }
    if (present == nullptr && entries.empty()) {
        return 0UZ;
    }

    json::Value&      annotations = detail::memberOrAppend(document, "annotations", json::Value::makeArray());
    const std::size_t removed     = annotations.eraseIf(std::move(owned));
    for (json::Value& entry : entries) {
        annotations.push(std::move(entry));
    }
    return removed;
}

/// True when the `core:extensions` array of `global` names `name`. `global` is a document's `global` or a `Global`'s `extra`.
[[nodiscard]] inline bool declaresExtension(const json::Value& global, std::string_view name) {
    const json::Value* declared = global.isObject() ? global.find("core:extensions") : nullptr;
    if (declared == nullptr || !declared->isArray()) {
        return false;
    }
    for (std::size_t i = 0UZ; i < declared->size(); ++i) {
        if (detail::namesExtension(declared->at(i), name)) {
            return true;
        }
    }
    return false;
}

/**
 * @brief Append an entry for `name` to the `core:extensions` array of `global`, after every entry there.
 *
 * Returns true when the entry was added, and false when `name` was already declared. The array is
 * appended to `global` when absent. Refuses a `global` that is not an object and a `core:extensions`
 * that is not an array (`meta_unparsable`).
 */
[[nodiscard]] inline std::expected<bool, Error> declareExtension(json::Value& global, std::string_view name, std::string_view version, bool optional) {
    auto declared = detail::extensionsOf(global);
    if (!declared) {
        return std::unexpected(declared.error());
    }
    if (declaresExtension(global, name)) {
        return false;
    }
    json::Value entry = json::Value::makeObject();
    entry.append("name", json::Value::fromString(std::string(name)));
    entry.append("version", json::Value::fromString(std::string(version)));
    entry.append("optional", json::Value::fromBool(optional));
    if (*declared == nullptr) {
        json::Value list = json::Value::makeArray();
        list.push(std::move(entry));
        global.append("core:extensions", std::move(list));
    } else {
        (*declared)->push(std::move(entry));
    }
    return true;
}

/**
 * @brief Remove every entry for `name` from the `core:extensions` array of `global`.
 *
 * The other entries keep their order. An array left empty is removed from `global`. Returns true when
 * an entry was removed. Refuses the shapes `declareExtension` refuses.
 */
[[nodiscard]] inline std::expected<bool, Error> withdrawExtension(json::Value& global, std::string_view name) {
    auto declared = detail::extensionsOf(global);
    if (!declared) {
        return std::unexpected(declared.error());
    }
    if (*declared == nullptr) {
        return false;
    }
    const std::size_t removed = (*declared)->eraseIf([name](const json::Value& entry) { return detail::namesExtension(entry, name); });
    if (removed != 0UZ && (*declared)->size() == 0UZ) {
        global.erase("core:extensions");
    }
    return removed != 0UZ;
}

/**
 * @brief The namespaces the document's keys use that `core:extensions` does not declare, in first-use order.
 *
 * The keys read are the members of `global`, of each capture and of each annotation. A key's namespace
 * is the text before its first colon. The `core` namespace and a key without a colon are not listed.
 */
[[nodiscard]] inline std::vector<std::string> undeclaredNamespaces(const json::Value& document) {
    const json::Value*       global = document.isObject() ? document.find("global") : nullptr;
    std::vector<std::string> found;
    const auto               visit = [&found, global](const json::Value& object) {
        if (!object.isObject()) {
            return;
        }
        for (std::size_t i = 0UZ; i < object.size(); ++i) {
            const std::string_view name = detail::namespaceOf(object.keyAt(i));
            if (name.empty() || name == "core" || std::ranges::find(found, name) != found.end()) {
                continue;
            }
            if (global != nullptr && declaresExtension(*global, name)) {
                continue;
            }
            found.emplace_back(name);
        }
    };
    if (global != nullptr) {
        visit(*global);
    }
    for (const std::string_view arrayKey : {std::string_view{"captures"}, std::string_view{"annotations"}}) {
        const json::Value* entries = document.isObject() ? document.find(arrayKey) : nullptr;
        if (entries == nullptr || !entries->isArray()) {
            continue;
        }
        for (std::size_t i = 0UZ; i < entries->size(); ++i) {
            visit(entries->at(i));
        }
    }
    return found;
}

} // namespace gr::sigmf

#endif // GNURADIO_ALGORITHM_SIGMF_DOCUMENT_HPP
