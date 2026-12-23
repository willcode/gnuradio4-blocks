// Generated from blocks/recipes/WbfmTransmit.yaml, the source of truth. Do not edit.
// Regenerate with gr4-recipe-gen. qa_Recipes diffs this file against a fresh emission.
#ifndef GNURADIO_RECIPES_WBFMTRANSMIT_HPP
#define GNURADIO_RECIPES_WBFMTRANSMIT_HPP

#include <memory>
#include <string>
#include <utility>

#include <gnuradio-4.0/Graph.hpp>
#include <gnuradio-4.0/Graph_yaml_importer.hpp>
#include <gnuradio-4.0/PluginLoader.hpp>

namespace gr::recipes {

struct WbfmTransmit {
    struct Parameters {
        // Required parameters are constructor arguments. Omitting one is a compile error.
        // The loader enforces the same requirement at run time.
        Parameters(float sample_rate_) : sample_rate(std::move(sample_rate_)) {}
        float sample_rate; // output sample rate in hertz (required)
        float deviation = 75000.0f; // peak FM deviation in hertz at an input of 1.0
        double tau = 7.5e-05; // pre-emphasis time constant in seconds, 0 to bypass
        float audio_rate = 48000.0f; // input audio sample rate in hertz
    };

    [[nodiscard]] static const gr::detail::YamlDefinitionsLoader::Definition& definition() {
        static const gr::detail::YamlDefinitionsLoader::Definition kDefinition = [] {
            gr::detail::YamlDefinitionsLoader::Definition def;
            def.metadata.block_type = "gr::recipes::WbfmTransmit";
            gr::Tensor<gr::pmt::Value> t0;
            gr::pmt::Value e1;
            gr::property_map m2;
            gr::Tensor<gr::pmt::Value> t3;
            gr::pmt::Value e4;
            gr::property_map m5;
            m5[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("output sample rate in hertz (required)"));
            m5[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("sample_rate"));
            m5[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("float32"));
            e4 = gr::pmt::Value(std::move(m5));
            t3.push_back(std::move(e4));
            gr::pmt::Value e6;
            gr::property_map m7;
            m7[std::pmr::string("default")] = gr::pmt::Value(75000.0f);
            m7[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("peak FM deviation in hertz at an input of 1.0"));
            m7[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("deviation"));
            m7[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("float32"));
            e6 = gr::pmt::Value(std::move(m7));
            t3.push_back(std::move(e6));
            gr::pmt::Value e8;
            gr::property_map m9;
            m9[std::pmr::string("default")] = gr::pmt::Value(7.5e-05);
            m9[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("pre-emphasis time constant in seconds, 0 to bypass"));
            m9[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("tau"));
            m9[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("float64"));
            e8 = gr::pmt::Value(std::move(m9));
            t3.push_back(std::move(e8));
            gr::pmt::Value e10;
            gr::property_map m11;
            m11[std::pmr::string("default")] = gr::pmt::Value(48000.0f);
            m11[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("input audio sample rate in hertz"));
            m11[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("audio_rate"));
            m11[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("float32"));
            e10 = gr::pmt::Value(std::move(m11));
            t3.push_back(std::move(e10));
            m2[std::pmr::string("exported_parameters")] = gr::pmt::Value(std::move(t3));
            gr::property_map m12;
            gr::Tensor<gr::pmt::Value> t13;
            gr::pmt::Value e14;
            gr::property_map m15;
            m15[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::filter::RationalResampler<float32>"));
            gr::property_map m16;
            m16[std::pmr::string("decimation")] = gr::pmt::Value(std::pmr::string("=audio_rate"));
            m16[std::pmr::string("interpolation")] = gr::pmt::Value(std::pmr::string("=sample_rate"));
            m16[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("resampler"));
            m15[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m16));
            e14 = gr::pmt::Value(std::move(m15));
            t13.push_back(std::move(e14));
            gr::pmt::Value e17;
            gr::property_map m18;
            m18[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::analog::FmPreemphasis<float32>"));
            gr::property_map m19;
            m19[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("preemphasis"));
            m19[std::pmr::string("sample_rate")] = gr::pmt::Value(std::pmr::string("=sample_rate"));
            m19[std::pmr::string("tau")] = gr::pmt::Value(std::pmr::string("=tau"));
            m18[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m19));
            e17 = gr::pmt::Value(std::move(m18));
            t13.push_back(std::move(e17));
            gr::pmt::Value e20;
            gr::property_map m21;
            m21[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::analog::FrequencyModulator<float32>"));
            gr::property_map m22;
            m22[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("modulator"));
            m22[std::pmr::string("sensitivity")] = gr::pmt::Value(std::pmr::string("=2 * pi * deviation / sample_rate"));
            m21[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m22));
            e20 = gr::pmt::Value(std::move(m21));
            t13.push_back(std::move(e20));
            m12[std::pmr::string("blocks")] = gr::pmt::Value(std::move(t13));
            gr::Tensor<gr::pmt::Value> t23;
            gr::pmt::Value e24;
            gr::Tensor<gr::pmt::Value> t25;
            gr::pmt::Value e26;
            e26 = gr::pmt::Value(std::pmr::string("resampler"));
            t25.push_back(std::move(e26));
            gr::pmt::Value e27;
            e27 = gr::pmt::Value(std::int64_t{0});
            t25.push_back(std::move(e27));
            gr::pmt::Value e28;
            e28 = gr::pmt::Value(std::pmr::string("preemphasis"));
            t25.push_back(std::move(e28));
            gr::pmt::Value e29;
            e29 = gr::pmt::Value(std::int64_t{0});
            t25.push_back(std::move(e29));
            e24 = gr::pmt::Value(std::move(t25));
            t23.push_back(std::move(e24));
            gr::pmt::Value e30;
            gr::Tensor<gr::pmt::Value> t31;
            gr::pmt::Value e32;
            e32 = gr::pmt::Value(std::pmr::string("preemphasis"));
            t31.push_back(std::move(e32));
            gr::pmt::Value e33;
            e33 = gr::pmt::Value(std::int64_t{0});
            t31.push_back(std::move(e33));
            gr::pmt::Value e34;
            e34 = gr::pmt::Value(std::pmr::string("modulator"));
            t31.push_back(std::move(e34));
            gr::pmt::Value e35;
            e35 = gr::pmt::Value(std::int64_t{0});
            t31.push_back(std::move(e35));
            e30 = gr::pmt::Value(std::move(t31));
            t23.push_back(std::move(e30));
            m12[std::pmr::string("connections")] = gr::pmt::Value(std::move(t23));
            gr::Tensor<gr::pmt::Value> t36;
            gr::pmt::Value e37;
            gr::Tensor<gr::pmt::Value> t38;
            gr::pmt::Value e39;
            e39 = gr::pmt::Value(std::pmr::string("resampler"));
            t38.push_back(std::move(e39));
            gr::pmt::Value e40;
            e40 = gr::pmt::Value(std::pmr::string("INPUT"));
            t38.push_back(std::move(e40));
            gr::pmt::Value e41;
            e41 = gr::pmt::Value(std::pmr::string("in"));
            t38.push_back(std::move(e41));
            gr::pmt::Value e42;
            e42 = gr::pmt::Value(std::pmr::string("in"));
            t38.push_back(std::move(e42));
            e37 = gr::pmt::Value(std::move(t38));
            t36.push_back(std::move(e37));
            gr::pmt::Value e43;
            gr::Tensor<gr::pmt::Value> t44;
            gr::pmt::Value e45;
            e45 = gr::pmt::Value(std::pmr::string("modulator"));
            t44.push_back(std::move(e45));
            gr::pmt::Value e46;
            e46 = gr::pmt::Value(std::pmr::string("OUTPUT"));
            t44.push_back(std::move(e46));
            gr::pmt::Value e47;
            e47 = gr::pmt::Value(std::pmr::string("out"));
            t44.push_back(std::move(e47));
            gr::pmt::Value e48;
            e48 = gr::pmt::Value(std::pmr::string("out"));
            t44.push_back(std::move(e48));
            e43 = gr::pmt::Value(std::move(t44));
            t36.push_back(std::move(e43));
            m12[std::pmr::string("exported_ports")] = gr::pmt::Value(std::move(t36));
            m2[std::pmr::string("graph")] = gr::pmt::Value(std::move(m12));
            m2[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("SUBGRAPH"));
            gr::property_map m49;
            m49[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("wbfm_transmit"));
            m2[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m49));
            e1 = gr::pmt::Value(std::move(m2));
            t0.push_back(std::move(e1));
            def.definition[std::pmr::string("blocks")] = gr::pmt::Value(std::move(t0));
            gr::property_map m50;
            m50[std::pmr::string("block_type")] = gr::pmt::Value(std::pmr::string("gr::recipes::WbfmTransmit"));
            m50[std::pmr::string("plugin_author")] = gr::pmt::Value(std::pmr::string("gnuradio4 recipes"));
            m50[std::pmr::string("plugin_license")] = gr::pmt::Value(std::pmr::string("MIT"));
            m50[std::pmr::string("plugin_name")] = gr::pmt::Value(std::pmr::string("GrRecipes"));
            m50[std::pmr::string("plugin_version")] = gr::pmt::Value(std::pmr::string("2026-10-20"));
            def.definition[std::pmr::string("definition_metadata")] = gr::pmt::Value(std::move(m50));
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

#endif // GNURADIO_RECIPES_WBFMTRANSMIT_HPP
