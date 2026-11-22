// Generated from blocks/recipes/WbfmMonoDemod.yaml, the source of truth. Do not edit.
// Regenerate with gr4-recipe-gen. qa_Recipes diffs this file against a fresh emission.
#ifndef GNURADIO_RECIPES_WBFMMONODEMOD_HPP
#define GNURADIO_RECIPES_WBFMMONODEMOD_HPP

#include <memory>
#include <string>
#include <utility>

#include <gnuradio-4.0/Graph.hpp>
#include <gnuradio-4.0/Graph_yaml_importer.hpp>
#include <gnuradio-4.0/PluginLoader.hpp>

namespace gr::recipes {

struct WbfmMonoDemod {
    struct Parameters {
        // Required parameters are constructor arguments. Omitting one is a compile error.
        // The loader enforces the same requirement at run time.
        Parameters(float sample_rate_) : sample_rate(std::move(sample_rate_)) {}
        float sample_rate; // front-end sample rate in hertz (required)
        std::uint32_t channel_decimation = std::uint32_t{1}; // input samples per channel sample, 1 for a pass-through
        double offset_hz = 0.0; // station offset from center in hertz (0 leaves the tuner inert)
        float deviation = 75000.0f; // peak FM deviation in hertz, 75 kHz for broadcast
        double tau = 7.5e-05; // de-emphasis time constant in seconds, 0 to bypass
        float audio_rate = 48000.0f; // output audio sample rate in hertz
    };

    [[nodiscard]] static const gr::detail::YamlDefinitionsLoader::Definition& definition() {
        static const gr::detail::YamlDefinitionsLoader::Definition kDefinition = [] {
            gr::detail::YamlDefinitionsLoader::Definition def;
            def.metadata.block_type = "gr::recipes::WbfmMonoDemod";
            gr::Tensor<gr::pmt::Value> t0;
            gr::pmt::Value e1;
            gr::property_map m2;
            gr::Tensor<gr::pmt::Value> t3;
            gr::pmt::Value e4;
            gr::property_map m5;
            m5[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("front-end sample rate in hertz (required)"));
            m5[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("sample_rate"));
            m5[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("float32"));
            e4 = gr::pmt::Value(std::move(m5));
            t3.push_back(std::move(e4));
            gr::pmt::Value e6;
            gr::property_map m7;
            m7[std::pmr::string("default")] = gr::pmt::Value(std::uint32_t{1});
            m7[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("input samples per channel sample, 1 for a pass-through"));
            m7[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("channel_decimation"));
            m7[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("uint32"));
            e6 = gr::pmt::Value(std::move(m7));
            t3.push_back(std::move(e6));
            gr::pmt::Value e8;
            gr::property_map m9;
            m9[std::pmr::string("default")] = gr::pmt::Value(0.0);
            m9[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("station offset from center in hertz (0 leaves the tuner inert)"));
            m9[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("offset_hz"));
            m9[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("float64"));
            e8 = gr::pmt::Value(std::move(m9));
            t3.push_back(std::move(e8));
            gr::pmt::Value e10;
            gr::property_map m11;
            m11[std::pmr::string("default")] = gr::pmt::Value(75000.0f);
            m11[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("peak FM deviation in hertz, 75 kHz for broadcast"));
            m11[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("deviation"));
            m11[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("float32"));
            e10 = gr::pmt::Value(std::move(m11));
            t3.push_back(std::move(e10));
            gr::pmt::Value e12;
            gr::property_map m13;
            m13[std::pmr::string("default")] = gr::pmt::Value(7.5e-05);
            m13[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("de-emphasis time constant in seconds, 0 to bypass"));
            m13[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("tau"));
            m13[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("float64"));
            e12 = gr::pmt::Value(std::move(m13));
            t3.push_back(std::move(e12));
            gr::pmt::Value e14;
            gr::property_map m15;
            m15[std::pmr::string("default")] = gr::pmt::Value(48000.0f);
            m15[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("output audio sample rate in hertz"));
            m15[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("audio_rate"));
            m15[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("float32"));
            e14 = gr::pmt::Value(std::move(m15));
            t3.push_back(std::move(e14));
            m2[std::pmr::string("exported_parameters")] = gr::pmt::Value(std::move(t3));
            gr::property_map m16;
            gr::Tensor<gr::pmt::Value> t17;
            gr::pmt::Value e18;
            gr::property_map m19;
            m19[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::math::Rotator<complex<float32>>"));
            gr::property_map m20;
            m20[std::pmr::string("frequency_shift")] = gr::pmt::Value(std::pmr::string("=-offset_hz"));
            m20[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("tuner"));
            m20[std::pmr::string("sample_rate")] = gr::pmt::Value(std::pmr::string("=sample_rate"));
            m19[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m20));
            e18 = gr::pmt::Value(std::move(m19));
            t17.push_back(std::move(e18));
            gr::pmt::Value e21;
            gr::property_map m22;
            m22[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::filter::StagedDecimator<complex<float32>>"));
            gr::property_map m23;
            m23[std::pmr::string("decimation")] = gr::pmt::Value(std::pmr::string("=channel_decimation"));
            m23[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("channel"));
            m22[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m23));
            e21 = gr::pmt::Value(std::move(m22));
            t17.push_back(std::move(e21));
            gr::pmt::Value e24;
            gr::property_map m25;
            m25[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::analog::QuadratureDemod<float32>"));
            gr::property_map m26;
            m26[std::pmr::string("gain")] = gr::pmt::Value(std::pmr::string("=sample_rate / (channel_decimation * 2 * pi * deviation)"));
            m26[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("discriminator"));
            m25[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m26));
            e24 = gr::pmt::Value(std::move(m25));
            t17.push_back(std::move(e24));
            gr::pmt::Value e27;
            gr::property_map m28;
            m28[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::filter::ArbitraryRateResampler<float32>"));
            gr::property_map m29;
            m29[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("audio"));
            m29[std::pmr::string("rate")] = gr::pmt::Value(std::pmr::string("=audio_rate * channel_decimation / sample_rate"));
            m28[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m29));
            e27 = gr::pmt::Value(std::move(m28));
            t17.push_back(std::move(e27));
            gr::pmt::Value e30;
            gr::property_map m31;
            m31[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::analog::FmDeemphasis<float32>"));
            gr::property_map m32;
            m32[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("deemphasis"));
            m32[std::pmr::string("sample_rate")] = gr::pmt::Value(std::pmr::string("=audio_rate"));
            m32[std::pmr::string("tau")] = gr::pmt::Value(std::pmr::string("=tau"));
            m31[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m32));
            e30 = gr::pmt::Value(std::move(m31));
            t17.push_back(std::move(e30));
            m16[std::pmr::string("blocks")] = gr::pmt::Value(std::move(t17));
            gr::Tensor<gr::pmt::Value> t33;
            gr::pmt::Value e34;
            gr::Tensor<gr::pmt::Value> t35;
            gr::pmt::Value e36;
            e36 = gr::pmt::Value(std::pmr::string("tuner"));
            t35.push_back(std::move(e36));
            gr::pmt::Value e37;
            e37 = gr::pmt::Value(std::int64_t{0});
            t35.push_back(std::move(e37));
            gr::pmt::Value e38;
            e38 = gr::pmt::Value(std::pmr::string("channel"));
            t35.push_back(std::move(e38));
            gr::pmt::Value e39;
            e39 = gr::pmt::Value(std::int64_t{0});
            t35.push_back(std::move(e39));
            e34 = gr::pmt::Value(std::move(t35));
            t33.push_back(std::move(e34));
            gr::pmt::Value e40;
            gr::Tensor<gr::pmt::Value> t41;
            gr::pmt::Value e42;
            e42 = gr::pmt::Value(std::pmr::string("channel"));
            t41.push_back(std::move(e42));
            gr::pmt::Value e43;
            e43 = gr::pmt::Value(std::int64_t{0});
            t41.push_back(std::move(e43));
            gr::pmt::Value e44;
            e44 = gr::pmt::Value(std::pmr::string("discriminator"));
            t41.push_back(std::move(e44));
            gr::pmt::Value e45;
            e45 = gr::pmt::Value(std::int64_t{0});
            t41.push_back(std::move(e45));
            e40 = gr::pmt::Value(std::move(t41));
            t33.push_back(std::move(e40));
            gr::pmt::Value e46;
            gr::Tensor<gr::pmt::Value> t47;
            gr::pmt::Value e48;
            e48 = gr::pmt::Value(std::pmr::string("discriminator"));
            t47.push_back(std::move(e48));
            gr::pmt::Value e49;
            e49 = gr::pmt::Value(std::int64_t{0});
            t47.push_back(std::move(e49));
            gr::pmt::Value e50;
            e50 = gr::pmt::Value(std::pmr::string("audio"));
            t47.push_back(std::move(e50));
            gr::pmt::Value e51;
            e51 = gr::pmt::Value(std::int64_t{0});
            t47.push_back(std::move(e51));
            e46 = gr::pmt::Value(std::move(t47));
            t33.push_back(std::move(e46));
            gr::pmt::Value e52;
            gr::Tensor<gr::pmt::Value> t53;
            gr::pmt::Value e54;
            e54 = gr::pmt::Value(std::pmr::string("audio"));
            t53.push_back(std::move(e54));
            gr::pmt::Value e55;
            e55 = gr::pmt::Value(std::int64_t{0});
            t53.push_back(std::move(e55));
            gr::pmt::Value e56;
            e56 = gr::pmt::Value(std::pmr::string("deemphasis"));
            t53.push_back(std::move(e56));
            gr::pmt::Value e57;
            e57 = gr::pmt::Value(std::int64_t{0});
            t53.push_back(std::move(e57));
            e52 = gr::pmt::Value(std::move(t53));
            t33.push_back(std::move(e52));
            m16[std::pmr::string("connections")] = gr::pmt::Value(std::move(t33));
            gr::Tensor<gr::pmt::Value> t58;
            gr::pmt::Value e59;
            gr::Tensor<gr::pmt::Value> t60;
            gr::pmt::Value e61;
            e61 = gr::pmt::Value(std::pmr::string("tuner"));
            t60.push_back(std::move(e61));
            gr::pmt::Value e62;
            e62 = gr::pmt::Value(std::pmr::string("INPUT"));
            t60.push_back(std::move(e62));
            gr::pmt::Value e63;
            e63 = gr::pmt::Value(std::pmr::string("in"));
            t60.push_back(std::move(e63));
            gr::pmt::Value e64;
            e64 = gr::pmt::Value(std::pmr::string("in"));
            t60.push_back(std::move(e64));
            e59 = gr::pmt::Value(std::move(t60));
            t58.push_back(std::move(e59));
            gr::pmt::Value e65;
            gr::Tensor<gr::pmt::Value> t66;
            gr::pmt::Value e67;
            e67 = gr::pmt::Value(std::pmr::string("deemphasis"));
            t66.push_back(std::move(e67));
            gr::pmt::Value e68;
            e68 = gr::pmt::Value(std::pmr::string("OUTPUT"));
            t66.push_back(std::move(e68));
            gr::pmt::Value e69;
            e69 = gr::pmt::Value(std::pmr::string("out"));
            t66.push_back(std::move(e69));
            gr::pmt::Value e70;
            e70 = gr::pmt::Value(std::pmr::string("out"));
            t66.push_back(std::move(e70));
            e65 = gr::pmt::Value(std::move(t66));
            t58.push_back(std::move(e65));
            m16[std::pmr::string("exported_ports")] = gr::pmt::Value(std::move(t58));
            m2[std::pmr::string("graph")] = gr::pmt::Value(std::move(m16));
            m2[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("SUBGRAPH"));
            gr::property_map m71;
            m71[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("wbfm_mono_demod"));
            m2[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m71));
            e1 = gr::pmt::Value(std::move(m2));
            t0.push_back(std::move(e1));
            def.definition[std::pmr::string("blocks")] = gr::pmt::Value(std::move(t0));
            gr::property_map m72;
            m72[std::pmr::string("block_type")] = gr::pmt::Value(std::pmr::string("gr::recipes::WbfmMonoDemod"));
            m72[std::pmr::string("plugin_author")] = gr::pmt::Value(std::pmr::string("gnuradio4 recipes"));
            m72[std::pmr::string("plugin_license")] = gr::pmt::Value(std::pmr::string("MIT"));
            m72[std::pmr::string("plugin_name")] = gr::pmt::Value(std::pmr::string("GrRecipes"));
            m72[std::pmr::string("plugin_version")] = gr::pmt::Value(std::pmr::string("2026-09-02"));
            def.definition[std::pmr::string("definition_metadata")] = gr::pmt::Value(std::move(m72));
            return def;
        }();
        return kDefinition;
    }

    // Builds the composite through the loader's instantiation path and adds it to `graph`.
    // The bindings attach as they do in the loader, and live parameter changes behave the same.
    // No YAML is parsed and no file is read.
    static std::shared_ptr<gr::BlockModel> emplace(gr::Graph& graph, Parameters parameters) {
        gr::property_map values;
        values[std::pmr::string("sample_rate")] = parameters.sample_rate;
        values[std::pmr::string("channel_decimation")] = parameters.channel_decimation;
        values[std::pmr::string("offset_hz")] = parameters.offset_hz;
        values[std::pmr::string("deviation")] = parameters.deviation;
        values[std::pmr::string("tau")] = parameters.tau;
        values[std::pmr::string("audio_rate")] = parameters.audio_rate;
        auto composite = gr::detail::instantiateBlockFromYamlDefinition(gr::globalPluginLoader(), definition(), values);
        if (!composite.has_value()) {
            return nullptr;
        }
        return graph.addBlock(*composite);
    }
};

} // namespace gr::recipes

#endif // GNURADIO_RECIPES_WBFMMONODEMOD_HPP
