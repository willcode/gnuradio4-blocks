#ifndef GNURADIO_CCSDS_TEST_REFUSAL_CHECKS_HPP
#define GNURADIO_CCSDS_TEST_REFUSAL_CHECKS_HPP

#include <algorithm>
#include <string>
#include <string_view>
#include <utility>

#include <boost/ut.hpp>

#include <gnuradio-4.0/Settings.hpp>

namespace qa_ccsds {

//! What a block built from @p settings refuses at its setup, empty when it takes them.
template<typename TBlock>
[[nodiscard]] gr::settings::Rejected refusedAtSetup(gr::property_map settings) {
    TBlock     block(std::move(settings));
    const auto setup = block.check({});
    return setup.has_value() ? gr::settings::Rejected{} : setup.error();
}

//! The reason @p rejected gives for @p key, or an empty text.
[[nodiscard]] inline std::string reasonFor(const gr::settings::Rejected& rejected, std::string_view key) {
    const auto found = std::ranges::find_if(rejected, [key](const gr::settings::Rejection& rejection) { return rejection.key == key; });
    return found == rejected.end() ? std::string{} : found->reason;
}

//! Expects @p rejected to refuse @p key; @p what names the case in a failure.
inline void expectRefused(const gr::settings::Rejected& rejected, std::string_view key, std::string_view what) {
    using namespace boost::ut;
    expect(!reasonFor(rejected, key).empty()) << what << "is refused under" << key << gr::settings::describeRejected(rejected);
}

} // namespace qa_ccsds

#endif // GNURADIO_CCSDS_TEST_REFUSAL_CHECKS_HPP
