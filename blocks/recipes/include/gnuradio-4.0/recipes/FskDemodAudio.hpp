// Generated from blocks/recipes/FskDemodAudio.yaml, the source of truth. Do not edit.
// Regenerate with gr4-recipe-gen. qa_Recipes diffs this file against a fresh emission.
#ifndef GNURADIO_RECIPES_FSKDEMODAUDIO_HPP
#define GNURADIO_RECIPES_FSKDEMODAUDIO_HPP

#include <memory>
#include <string>
#include <utility>

#include <gnuradio-4.0/Graph.hpp>
#include <gnuradio-4.0/Graph_yaml_importer.hpp>
#include <gnuradio-4.0/PluginLoader.hpp>

namespace gr::recipes {

struct FskDemodAudio {
    struct Parameters {
        // Required parameters are constructor arguments. Omitting one is a compile error.
        // The loader enforces the same requirement at run time.
        Parameters(float sample_rate_, float symbol_rate_) : sample_rate(std::move(sample_rate_)), symbol_rate(std::move(symbol_rate_)) {}
        float sample_rate; // input sample rate in hertz (required)
        float symbol_rate; // symbol rate in hertz (required)
        double lowpass_bandwidth = 0.5; // post-detection lowpass cutoff in multiples of the symbol rate
        double noise_bandwidth = 0.002; // closed-loop noise bandwidth of the timing recovery, normalized to the symbol rate
        std::string detector = std::string("mueller_muller"); // timing error detector: mueller_muller, modified_mueller_muller, zero_crossing, gardner, early_late, signal_times_slope_ml or signum_times_slope_ml
    };

    [[nodiscard]] static const gr::detail::YamlDefinitionsLoader::Definition& definition() {
        static const gr::detail::YamlDefinitionsLoader::Definition kDefinition = [] {
            gr::detail::YamlDefinitionsLoader::Definition def;
            def.metadata.block_type = "gr::recipes::FskDemodAudio";
            gr::Tensor<gr::pmt::Value> t0;
            gr::pmt::Value e1;
            gr::property_map m2;
            gr::Tensor<gr::pmt::Value> t3;
            gr::pmt::Value e4;
            gr::property_map m5;
            m5[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("input sample rate in hertz (required)"));
            m5[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("sample_rate"));
            m5[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("float32"));
            e4 = gr::pmt::Value(std::move(m5));
            t3.push_back(std::move(e4));
            gr::pmt::Value e6;
            gr::property_map m7;
            m7[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("symbol rate in hertz (required)"));
            m7[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("symbol_rate"));
            m7[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("float32"));
            e6 = gr::pmt::Value(std::move(m7));
            t3.push_back(std::move(e6));
            gr::pmt::Value e8;
            gr::property_map m9;
            m9[std::pmr::string("default")] = gr::pmt::Value(0.5);
            m9[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("post-detection lowpass cutoff in multiples of the symbol rate"));
            m9[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("lowpass_bandwidth"));
            m9[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("float64"));
            e8 = gr::pmt::Value(std::move(m9));
            t3.push_back(std::move(e8));
            gr::pmt::Value e10;
            gr::property_map m11;
            m11[std::pmr::string("default")] = gr::pmt::Value(0.002);
            m11[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("closed-loop noise bandwidth of the timing recovery, normalized to the symbol rate"));
            m11[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("noise_bandwidth"));
            m11[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("float64"));
            e10 = gr::pmt::Value(std::move(m11));
            t3.push_back(std::move(e10));
            gr::pmt::Value e12;
            gr::property_map m13;
            m13[std::pmr::string("default")] = gr::pmt::Value(std::pmr::string("mueller_muller"));
            m13[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("timing error detector: mueller_muller, modified_mueller_muller, zero_crossing, gardner, early_late, signal_times_slope_ml or signum_times_slope_ml"));
            m13[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("detector"));
            m13[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("string"));
            e12 = gr::pmt::Value(std::move(m13));
            t3.push_back(std::move(e12));
            m2[std::pmr::string("exported_parameters")] = gr::pmt::Value(std::move(t3));
            gr::property_map m14;
            gr::Tensor<gr::pmt::Value> t15;
            gr::pmt::Value e16;
            gr::property_map m17;
            m17[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::filter::DesignedFilter<float32, float32>"));
            gr::property_map m18;
            m18[std::pmr::string("cutoff")] = gr::pmt::Value(std::pmr::string("=lowpass_bandwidth * symbol_rate"));
            m18[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("lowpass"));
            m18[std::pmr::string("profile")] = gr::pmt::Value(std::pmr::string("lowpass"));
            m18[std::pmr::string("sample_rate")] = gr::pmt::Value(std::pmr::string("=sample_rate"));
            m18[std::pmr::string("transition_width")] = gr::pmt::Value(std::pmr::string("=0.5 * lowpass_bandwidth * symbol_rate"));
            m17[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m18));
            e16 = gr::pmt::Value(std::move(m17));
            t15.push_back(std::move(e16));
            gr::pmt::Value e19;
            gr::property_map m20;
            m20[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::sync::SymbolSync<float32>"));
            gr::property_map m21;
            m21[std::pmr::string("detector")] = gr::pmt::Value(std::pmr::string("=detector"));
            m21[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("timing"));
            m21[std::pmr::string("noise_bandwidth")] = gr::pmt::Value(std::pmr::string("=noise_bandwidth"));
            m21[std::pmr::string("samples_per_symbol")] = gr::pmt::Value(std::pmr::string("=sample_rate / symbol_rate"));
            m20[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m21));
            e19 = gr::pmt::Value(std::move(m20));
            t15.push_back(std::move(e19));
            gr::pmt::Value e22;
            gr::property_map m23;
            m23[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::digital::PamSlicer<float32>"));
            gr::property_map m24;
            m24[std::pmr::string("n_levels")] = gr::pmt::Value(std::uint32_t{2});
            m24[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("slicer"));
            m23[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m24));
            e22 = gr::pmt::Value(std::move(m23));
            t15.push_back(std::move(e22));
            m14[std::pmr::string("blocks")] = gr::pmt::Value(std::move(t15));
            gr::Tensor<gr::pmt::Value> t25;
            gr::pmt::Value e26;
            gr::Tensor<gr::pmt::Value> t27;
            gr::pmt::Value e28;
            e28 = gr::pmt::Value(std::pmr::string("lowpass"));
            t27.push_back(std::move(e28));
            gr::pmt::Value e29;
            e29 = gr::pmt::Value(std::int64_t{0});
            t27.push_back(std::move(e29));
            gr::pmt::Value e30;
            e30 = gr::pmt::Value(std::pmr::string("timing"));
            t27.push_back(std::move(e30));
            gr::pmt::Value e31;
            e31 = gr::pmt::Value(std::int64_t{0});
            t27.push_back(std::move(e31));
            e26 = gr::pmt::Value(std::move(t27));
            t25.push_back(std::move(e26));
            gr::pmt::Value e32;
            gr::Tensor<gr::pmt::Value> t33;
            gr::pmt::Value e34;
            e34 = gr::pmt::Value(std::pmr::string("timing"));
            t33.push_back(std::move(e34));
            gr::pmt::Value e35;
            e35 = gr::pmt::Value(std::int64_t{0});
            t33.push_back(std::move(e35));
            gr::pmt::Value e36;
            e36 = gr::pmt::Value(std::pmr::string("slicer"));
            t33.push_back(std::move(e36));
            gr::pmt::Value e37;
            e37 = gr::pmt::Value(std::int64_t{0});
            t33.push_back(std::move(e37));
            e32 = gr::pmt::Value(std::move(t33));
            t25.push_back(std::move(e32));
            m14[std::pmr::string("connections")] = gr::pmt::Value(std::move(t25));
            gr::Tensor<gr::pmt::Value> t38;
            gr::pmt::Value e39;
            gr::Tensor<gr::pmt::Value> t40;
            gr::pmt::Value e41;
            e41 = gr::pmt::Value(std::pmr::string("lowpass"));
            t40.push_back(std::move(e41));
            gr::pmt::Value e42;
            e42 = gr::pmt::Value(std::pmr::string("INPUT"));
            t40.push_back(std::move(e42));
            gr::pmt::Value e43;
            e43 = gr::pmt::Value(std::pmr::string("in"));
            t40.push_back(std::move(e43));
            gr::pmt::Value e44;
            e44 = gr::pmt::Value(std::pmr::string("in"));
            t40.push_back(std::move(e44));
            e39 = gr::pmt::Value(std::move(t40));
            t38.push_back(std::move(e39));
            gr::pmt::Value e45;
            gr::Tensor<gr::pmt::Value> t46;
            gr::pmt::Value e47;
            e47 = gr::pmt::Value(std::pmr::string("slicer"));
            t46.push_back(std::move(e47));
            gr::pmt::Value e48;
            e48 = gr::pmt::Value(std::pmr::string("OUTPUT"));
            t46.push_back(std::move(e48));
            gr::pmt::Value e49;
            e49 = gr::pmt::Value(std::pmr::string("out"));
            t46.push_back(std::move(e49));
            gr::pmt::Value e50;
            e50 = gr::pmt::Value(std::pmr::string("out"));
            t46.push_back(std::move(e50));
            e45 = gr::pmt::Value(std::move(t46));
            t38.push_back(std::move(e45));
            m14[std::pmr::string("exported_ports")] = gr::pmt::Value(std::move(t38));
            m2[std::pmr::string("graph")] = gr::pmt::Value(std::move(m14));
            m2[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("SUBGRAPH"));
            gr::property_map m51;
            m51[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("fsk_demod_audio"));
            m2[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m51));
            e1 = gr::pmt::Value(std::move(m2));
            t0.push_back(std::move(e1));
            def.definition[std::pmr::string("blocks")] = gr::pmt::Value(std::move(t0));
            gr::property_map m52;
            m52[std::pmr::string("block_type")] = gr::pmt::Value(std::pmr::string("gr::recipes::FskDemodAudio"));
            m52[std::pmr::string("plugin_author")] = gr::pmt::Value(std::pmr::string("gnuradio4 recipes"));
            m52[std::pmr::string("plugin_license")] = gr::pmt::Value(std::pmr::string("MIT"));
            m52[std::pmr::string("plugin_name")] = gr::pmt::Value(std::pmr::string("GrRecipes"));
            m52[std::pmr::string("plugin_version")] = gr::pmt::Value(std::pmr::string("2026-09-02"));
            def.definition[std::pmr::string("definition_metadata")] = gr::pmt::Value(std::move(m52));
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
        values[std::pmr::string("symbol_rate")] = parameters.symbol_rate;
        values[std::pmr::string("lowpass_bandwidth")] = parameters.lowpass_bandwidth;
        values[std::pmr::string("noise_bandwidth")] = parameters.noise_bandwidth;
        values[std::pmr::string("detector")] = std::pmr::string(parameters.detector);
        auto composite = gr::detail::instantiateBlockFromYamlDefinition(gr::globalPluginLoader(), definition(), values);
        if (!composite.has_value()) {
            return nullptr;
        }
        return graph.addBlock(*composite);
    }
};

} // namespace gr::recipes

#endif // GNURADIO_RECIPES_FSKDEMODAUDIO_HPP
