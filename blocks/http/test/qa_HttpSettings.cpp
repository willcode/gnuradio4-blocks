#include <boost/ut.hpp>

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <format>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

#include <gnuradio-4.0/http/HttpBlock.hpp>
#include <gnuradio-4.0/testing/InitChecks.hpp>
#include <gnuradio-4.0/testing/TestSpans.hpp>

// The settings of the http blocks, read through local files: these cases need no server, so they run where the HTTP
// cases of qa_HttpBlock do not.
const boost::ut::suite<"http block settings"> httpSettingsTests = [] {
    using namespace boost::ut;

    "the http blocks initialize at each setting"_test = [] {
        using gr::testing::requiredInitFailures;
        const auto report   = [](const std::vector<std::string>& failures) { return std::format("{}", failures); };
        auto       failures = requiredInitFailures<gr::blocks::http::HttpSource>({{"url", std::string("http://127.0.0.1:8080/echo")}}, {{"type", std::string("subscribe")}, {"chunk_bytes", gr::Size_t{64U}}});
        expect(failures.empty()) << report(failures);
        failures = requiredInitFailures<gr::blocks::http::HttpSink>({{"url", std::string("http://127.0.0.1:8080/number")}}, {{"content_type", std::string("text/plain")}});
        expect(failures.empty()) << report(failures);
    };

    "a running HttpSource reads a new url, and keeps its reader when the new one cannot start"_test = [] {
        using gr::lifecycle::State;
        const auto                  stamp     = std::chrono::steady_clock::now().time_since_epoch().count();
        const std::filesystem::path directory = std::filesystem::temp_directory_path();
        const std::filesystem::path first     = directory / std::format("gr4-http-first-{}.txt", stamp);
        const std::filesystem::path second    = directory / std::format("gr4-http-second-{}.txt", stamp);
        std::ofstream(first) << "first";
        std::ofstream(second) << "second";
        const std::string firstUrl  = "file:" + first.string();
        const std::string secondUrl = "file:" + second.string();

        gr::blocks::http::HttpSource source({{"url", firstUrl}});
        expect(fatal(source.check({}).has_value()));
        expect(fatal(source.changeStateTo(State::INITIALISED).has_value() && source.changeStateTo(State::RUNNING).has_value()));

        expect(gr::testing::setAndApply(gr::settings::detail::settingsOf(source), {{"url", secondUrl}}).empty()) << "a url the reader takes applies";
        expect(eq(source.settings.url.value, secondUrl));

        const gr::settings::Rejected failed = gr::testing::setAndApply(gr::settings::detail::settingsOf(source), {{"url", std::string("unknown-scheme://nowhere")}});
        expect(eq(failed.size(), 1UZ));
        expect(!failed.empty() && failed.front().key == "url" && failed.front().reason.contains("cannot read the endpoint")) << (failed.empty() ? std::string{} : failed.front().reason);
        expect(eq(source.get<std::string>("url").value_or(std::string{}), secondUrl)) << "the failed key takes back its value";

        expect(source.changeStateTo(State::REQUESTED_STOP).has_value() && source.changeStateTo(State::STOPPED).has_value());
        std::filesystem::remove(first);
        std::filesystem::remove(second);
    };

    "a read the reader fails ends the source's work with ERROR"_test = [] {
        using gr::lifecycle::State;
        const auto                  stamp   = std::chrono::steady_clock::now().time_since_epoch().count();
        const std::filesystem::path missing = std::filesystem::temp_directory_path() / std::format("gr4-http-missing-{}.txt", stamp);

        gr::blocks::http::HttpSource source({{"url", "file:" + missing.string()}});
        expect(fatal(source.check({}).has_value()));
        expect(fatal(source.changeStateTo(State::INITIALISED).has_value() && source.changeStateTo(State::RUNNING).has_value()));

        std::vector<gr::pmt::Value::Map> buffer(1UZ);
        gr::work::Status                 status   = gr::work::Status::OK;
        const auto                       deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        while (status == gr::work::Status::OK && std::chrono::steady_clock::now() < deadline) {
            gr::blocks::testing::span::OutputSpan<gr::pmt::Value::Map> out{std::span<gr::pmt::Value::Map>(buffer)};
            status = source.processBulk(out);
            if (status == gr::work::Status::OK) {
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
        }
        expect(status == gr::work::Status::ERROR) << "the reader's refusal of a missing file";

        expect(source.changeStateTo(State::REQUESTED_STOP).has_value() && source.changeStateTo(State::STOPPED).has_value());
    };

    "HttpSource refuses at start a url the reader does not take"_test = [] {
        using gr::lifecycle::State;
        gr::blocks::http::HttpSource source({{"url", std::string("unknown-scheme://nowhere")}});
        expect(fatal(source.check({}).has_value()));
        expect(fatal(source.changeStateTo(State::INITIALISED).has_value()));
        const auto started = source.changeStateTo(State::RUNNING);
        expect(fatal(!started.has_value()));
        expect(started.error().message.contains("unknown-scheme://nowhere")) << started.error().message;
    };

    "HttpSink ends its work with ERROR when the writer refuses the url or fails the write"_test = [] {
        using gr::lifecycle::State;
        const auto                      stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        const std::filesystem::path     plain = std::filesystem::temp_directory_path() / std::format("gr4-http-plain-{}.txt", stamp);
        const std::vector<std::uint8_t> bytes{1U, 2U, 3U};
        std::ofstream(plain) << "plain";

        gr::blocks::http::HttpSink refusing({{"url", std::string("unknown-scheme://nowhere")}});
        expect(fatal(refusing.check({}).has_value()));
        expect(fatal(refusing.changeStateTo(State::INITIALISED).has_value() && refusing.changeStateTo(State::RUNNING).has_value()));
        gr::blocks::testing::span::InputSpan<std::uint8_t> refused{std::span<const std::uint8_t>(bytes)};
        expect(refusing.processBulk(refused) == gr::work::Status::ERROR) << "writeAsync refuses the scheme";
        expect(refusing.changeStateTo(State::REQUESTED_STOP).has_value() && refusing.changeStateTo(State::STOPPED).has_value());

        // the file lies under a regular file, which the writer cannot create as a directory
        gr::blocks::http::HttpSink failing({{"url", "file:" + (plain / "out.bin").string()}});
        expect(fatal(failing.check({}).has_value()));
        expect(fatal(failing.changeStateTo(State::INITIALISED).has_value() && failing.changeStateTo(State::RUNNING).has_value()));
        gr::blocks::testing::span::InputSpan<std::uint8_t> first{std::span<const std::uint8_t>(bytes)};
        expect(fatal(failing.processBulk(first) == gr::work::Status::OK)) << "the writer starts";
        gr::work::Status status   = gr::work::Status::INSUFFICIENT_INPUT_ITEMS;
        const auto       deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        while (status == gr::work::Status::INSUFFICIENT_INPUT_ITEMS && std::chrono::steady_clock::now() < deadline) {
            gr::blocks::testing::span::InputSpan<std::uint8_t> next{std::span<const std::uint8_t>(bytes)};
            status = failing.processBulk(next);
            if (status == gr::work::Status::INSUFFICIENT_INPUT_ITEMS) {
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
        }
        expect(status == gr::work::Status::ERROR) << "the next call returns the writer's failure";
        expect(failing.changeStateTo(State::REQUESTED_STOP).has_value() && failing.changeStateTo(State::STOPPED).has_value());
        std::filesystem::remove(plain);
    };
};

int main() { /* not needed for UT */ }
