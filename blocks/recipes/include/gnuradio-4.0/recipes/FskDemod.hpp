// Generated from blocks/recipes/FskDemod.yaml, the source of truth. Do not edit.
// Regenerate with gr4-recipe-gen. qa_Recipes diffs this file against a fresh emission.
#ifndef GNURADIO_RECIPES_FSKDEMOD_HPP
#define GNURADIO_RECIPES_FSKDEMOD_HPP

#include <memory>
#include <string>
#include <utility>

#include <gnuradio-4.0/Graph.hpp>
#include <gnuradio-4.0/Graph_yaml_importer.hpp>
#include <gnuradio-4.0/PluginLoader.hpp>

namespace gr::recipes {

struct FskDemod {
    struct Parameters {
        // Required parameters are constructor arguments. Omitting one is a compile error.
        // The loader enforces the same requirement at run time.
        Parameters(float sample_rate_, float symbol_rate_, double modulation_index_) : sample_rate(std::move(sample_rate_)), symbol_rate(std::move(symbol_rate_)), modulation_index(std::move(modulation_index_)) {}
        float sample_rate; // input sample rate in hertz (required)
        float symbol_rate; // symbol rate in hertz (required)
        double modulation_index; // signed modulation index h (required), negative when the higher tone is zero
        double channel_bandwidth = 0.6; // pre-discriminator filter cutoff in multiples of the symbol rate
        double lowpass_bandwidth = 0.5; // post-discriminator lowpass cutoff in multiples of the symbol rate
        double noise_bandwidth = 0.002; // closed-loop noise bandwidth of the timing recovery, normalized to the symbol rate
        std::string detector = std::string("mueller_muller"); // timing error detector: mueller_muller, modified_mueller_muller, zero_crossing, gardner, early_late, signal_times_slope_ml or signum_times_slope_ml
        std::uint32_t preamble_symbols = std::uint32_t{0}; // alternating training symbols a burst opens with, 0 to disable the preset
    };

    [[nodiscard]] static const gr::detail::YamlDefinitionsLoader::Definition& definition() {
        static const gr::detail::YamlDefinitionsLoader::Definition kDefinition = [] {
            gr::detail::YamlDefinitionsLoader::Definition def;
            def.metadata.block_type = "gr::recipes::FskDemod";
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
            m9[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("signed modulation index h (required), negative when the higher tone is zero"));
            m9[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("modulation_index"));
            m9[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("float64"));
            e8 = gr::pmt::Value(std::move(m9));
            t3.push_back(std::move(e8));
            gr::pmt::Value e10;
            gr::property_map m11;
            m11[std::pmr::string("default")] = gr::pmt::Value(0.6);
            m11[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("pre-discriminator filter cutoff in multiples of the symbol rate"));
            m11[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("channel_bandwidth"));
            m11[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("float64"));
            e10 = gr::pmt::Value(std::move(m11));
            t3.push_back(std::move(e10));
            gr::pmt::Value e12;
            gr::property_map m13;
            m13[std::pmr::string("default")] = gr::pmt::Value(0.5);
            m13[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("post-discriminator lowpass cutoff in multiples of the symbol rate"));
            m13[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("lowpass_bandwidth"));
            m13[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("float64"));
            e12 = gr::pmt::Value(std::move(m13));
            t3.push_back(std::move(e12));
            gr::pmt::Value e14;
            gr::property_map m15;
            m15[std::pmr::string("default")] = gr::pmt::Value(0.002);
            m15[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("closed-loop noise bandwidth of the timing recovery, normalized to the symbol rate"));
            m15[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("noise_bandwidth"));
            m15[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("float64"));
            e14 = gr::pmt::Value(std::move(m15));
            t3.push_back(std::move(e14));
            gr::pmt::Value e16;
            gr::property_map m17;
            m17[std::pmr::string("default")] = gr::pmt::Value(std::pmr::string("mueller_muller"));
            m17[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("timing error detector: mueller_muller, modified_mueller_muller, zero_crossing, gardner, early_late, signal_times_slope_ml or signum_times_slope_ml"));
            m17[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("detector"));
            m17[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("string"));
            e16 = gr::pmt::Value(std::move(m17));
            t3.push_back(std::move(e16));
            gr::pmt::Value e18;
            gr::property_map m19;
            m19[std::pmr::string("default")] = gr::pmt::Value(std::uint32_t{0});
            m19[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("alternating training symbols a burst opens with, 0 to disable the preset"));
            m19[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("preamble_symbols"));
            m19[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("uint32"));
            e18 = gr::pmt::Value(std::move(m19));
            t3.push_back(std::move(e18));
            m2[std::pmr::string("exported_parameters")] = gr::pmt::Value(std::move(t3));
            gr::property_map m20;
            gr::Tensor<gr::pmt::Value> t21;
            gr::pmt::Value e22;
            gr::property_map m23;
            m23[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::filter::DesignedFilter<complex<float32>, float32>"));
            gr::property_map m24;
            m24[std::pmr::string("cutoff")] = gr::pmt::Value(std::pmr::string("=channel_bandwidth * symbol_rate"));
            m24[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("channel"));
            m24[std::pmr::string("profile")] = gr::pmt::Value(std::pmr::string("lowpass"));
            m24[std::pmr::string("sample_rate")] = gr::pmt::Value(std::pmr::string("=sample_rate"));
            m24[std::pmr::string("transition_width")] = gr::pmt::Value(std::pmr::string("=0.5 * channel_bandwidth * symbol_rate"));
            m23[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m24));
            e22 = gr::pmt::Value(std::move(m23));
            t21.push_back(std::move(e22));
            gr::pmt::Value e25;
            gr::property_map m26;
            m26[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::analog::QuadratureDemod<float32>"));
            gr::property_map m27;
            m27[std::pmr::string("gain")] = gr::pmt::Value(std::pmr::string("=sample_rate / (symbol_rate * pi * modulation_index)"));
            m27[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("discriminator"));
            m26[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m27));
            e25 = gr::pmt::Value(std::move(m26));
            t21.push_back(std::move(e25));
            gr::pmt::Value e28;
            gr::property_map m29;
            m29[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::filter::DesignedFilter<float32, float32>"));
            gr::property_map m30;
            m30[std::pmr::string("cutoff")] = gr::pmt::Value(std::pmr::string("=lowpass_bandwidth * symbol_rate"));
            m30[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("lowpass"));
            m30[std::pmr::string("profile")] = gr::pmt::Value(std::pmr::string("lowpass"));
            m30[std::pmr::string("sample_rate")] = gr::pmt::Value(std::pmr::string("=sample_rate"));
            m30[std::pmr::string("transition_width")] = gr::pmt::Value(std::pmr::string("=0.5 * lowpass_bandwidth * symbol_rate"));
            m29[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m30));
            e28 = gr::pmt::Value(std::move(m29));
            t21.push_back(std::move(e28));
            gr::pmt::Value e31;
            gr::property_map m32;
            m32[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::sync::PreambleTiming<float32>"));
            gr::property_map m33;
            m33[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("preamble"));
            m33[std::pmr::string("preamble_symbols")] = gr::pmt::Value(std::pmr::string("=preamble_symbols"));
            m33[std::pmr::string("sample_rate")] = gr::pmt::Value(std::pmr::string("=sample_rate"));
            m33[std::pmr::string("symbol_rate")] = gr::pmt::Value(std::pmr::string("=symbol_rate"));
            m32[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m33));
            e31 = gr::pmt::Value(std::move(m32));
            t21.push_back(std::move(e31));
            gr::pmt::Value e34;
            gr::property_map m35;
            m35[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::sync::SymbolSync<float32>"));
            gr::property_map m36;
            m36[std::pmr::string("detector")] = gr::pmt::Value(std::pmr::string("=detector"));
            m36[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("timing"));
            m36[std::pmr::string("noise_bandwidth")] = gr::pmt::Value(std::pmr::string("=noise_bandwidth"));
            m36[std::pmr::string("samples_per_symbol")] = gr::pmt::Value(std::pmr::string("=sample_rate / symbol_rate"));
            m35[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m36));
            e34 = gr::pmt::Value(std::move(m35));
            t21.push_back(std::move(e34));
            gr::pmt::Value e37;
            gr::property_map m38;
            m38[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::digital::PamSlicer<float32>"));
            gr::property_map m39;
            m39[std::pmr::string("n_levels")] = gr::pmt::Value(std::uint32_t{2});
            m39[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("slicer"));
            m38[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m39));
            e37 = gr::pmt::Value(std::move(m38));
            t21.push_back(std::move(e37));
            m20[std::pmr::string("blocks")] = gr::pmt::Value(std::move(t21));
            gr::Tensor<gr::pmt::Value> t40;
            gr::pmt::Value e41;
            gr::Tensor<gr::pmt::Value> t42;
            gr::pmt::Value e43;
            e43 = gr::pmt::Value(std::pmr::string("channel"));
            t42.push_back(std::move(e43));
            gr::pmt::Value e44;
            e44 = gr::pmt::Value(std::int64_t{0});
            t42.push_back(std::move(e44));
            gr::pmt::Value e45;
            e45 = gr::pmt::Value(std::pmr::string("discriminator"));
            t42.push_back(std::move(e45));
            gr::pmt::Value e46;
            e46 = gr::pmt::Value(std::int64_t{0});
            t42.push_back(std::move(e46));
            e41 = gr::pmt::Value(std::move(t42));
            t40.push_back(std::move(e41));
            gr::pmt::Value e47;
            gr::Tensor<gr::pmt::Value> t48;
            gr::pmt::Value e49;
            e49 = gr::pmt::Value(std::pmr::string("discriminator"));
            t48.push_back(std::move(e49));
            gr::pmt::Value e50;
            e50 = gr::pmt::Value(std::int64_t{0});
            t48.push_back(std::move(e50));
            gr::pmt::Value e51;
            e51 = gr::pmt::Value(std::pmr::string("lowpass"));
            t48.push_back(std::move(e51));
            gr::pmt::Value e52;
            e52 = gr::pmt::Value(std::int64_t{0});
            t48.push_back(std::move(e52));
            e47 = gr::pmt::Value(std::move(t48));
            t40.push_back(std::move(e47));
            gr::pmt::Value e53;
            gr::Tensor<gr::pmt::Value> t54;
            gr::pmt::Value e55;
            e55 = gr::pmt::Value(std::pmr::string("lowpass"));
            t54.push_back(std::move(e55));
            gr::pmt::Value e56;
            e56 = gr::pmt::Value(std::int64_t{0});
            t54.push_back(std::move(e56));
            gr::pmt::Value e57;
            e57 = gr::pmt::Value(std::pmr::string("preamble"));
            t54.push_back(std::move(e57));
            gr::pmt::Value e58;
            e58 = gr::pmt::Value(std::int64_t{0});
            t54.push_back(std::move(e58));
            e53 = gr::pmt::Value(std::move(t54));
            t40.push_back(std::move(e53));
            gr::pmt::Value e59;
            gr::Tensor<gr::pmt::Value> t60;
            gr::pmt::Value e61;
            e61 = gr::pmt::Value(std::pmr::string("preamble"));
            t60.push_back(std::move(e61));
            gr::pmt::Value e62;
            e62 = gr::pmt::Value(std::int64_t{0});
            t60.push_back(std::move(e62));
            gr::pmt::Value e63;
            e63 = gr::pmt::Value(std::pmr::string("timing"));
            t60.push_back(std::move(e63));
            gr::pmt::Value e64;
            e64 = gr::pmt::Value(std::int64_t{0});
            t60.push_back(std::move(e64));
            e59 = gr::pmt::Value(std::move(t60));
            t40.push_back(std::move(e59));
            gr::pmt::Value e65;
            gr::Tensor<gr::pmt::Value> t66;
            gr::pmt::Value e67;
            e67 = gr::pmt::Value(std::pmr::string("timing"));
            t66.push_back(std::move(e67));
            gr::pmt::Value e68;
            e68 = gr::pmt::Value(std::int64_t{0});
            t66.push_back(std::move(e68));
            gr::pmt::Value e69;
            e69 = gr::pmt::Value(std::pmr::string("slicer"));
            t66.push_back(std::move(e69));
            gr::pmt::Value e70;
            e70 = gr::pmt::Value(std::int64_t{0});
            t66.push_back(std::move(e70));
            e65 = gr::pmt::Value(std::move(t66));
            t40.push_back(std::move(e65));
            m20[std::pmr::string("connections")] = gr::pmt::Value(std::move(t40));
            gr::Tensor<gr::pmt::Value> t71;
            gr::pmt::Value e72;
            gr::Tensor<gr::pmt::Value> t73;
            gr::pmt::Value e74;
            e74 = gr::pmt::Value(std::pmr::string("channel"));
            t73.push_back(std::move(e74));
            gr::pmt::Value e75;
            e75 = gr::pmt::Value(std::pmr::string("INPUT"));
            t73.push_back(std::move(e75));
            gr::pmt::Value e76;
            e76 = gr::pmt::Value(std::pmr::string("in"));
            t73.push_back(std::move(e76));
            gr::pmt::Value e77;
            e77 = gr::pmt::Value(std::pmr::string("in"));
            t73.push_back(std::move(e77));
            e72 = gr::pmt::Value(std::move(t73));
            t71.push_back(std::move(e72));
            gr::pmt::Value e78;
            gr::Tensor<gr::pmt::Value> t79;
            gr::pmt::Value e80;
            e80 = gr::pmt::Value(std::pmr::string("slicer"));
            t79.push_back(std::move(e80));
            gr::pmt::Value e81;
            e81 = gr::pmt::Value(std::pmr::string("OUTPUT"));
            t79.push_back(std::move(e81));
            gr::pmt::Value e82;
            e82 = gr::pmt::Value(std::pmr::string("out"));
            t79.push_back(std::move(e82));
            gr::pmt::Value e83;
            e83 = gr::pmt::Value(std::pmr::string("out"));
            t79.push_back(std::move(e83));
            e78 = gr::pmt::Value(std::move(t79));
            t71.push_back(std::move(e78));
            m20[std::pmr::string("exported_ports")] = gr::pmt::Value(std::move(t71));
            m2[std::pmr::string("graph")] = gr::pmt::Value(std::move(m20));
            m2[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("SUBGRAPH"));
            gr::property_map m84;
            m84[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("fsk_demod"));
            m2[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m84));
            e1 = gr::pmt::Value(std::move(m2));
            t0.push_back(std::move(e1));
            def.definition[std::pmr::string("blocks")] = gr::pmt::Value(std::move(t0));
            gr::property_map m85;
            m85[std::pmr::string("block_type")] = gr::pmt::Value(std::pmr::string("gr::recipes::FskDemod"));
            m85[std::pmr::string("plugin_author")] = gr::pmt::Value(std::pmr::string("gnuradio4 recipes"));
            m85[std::pmr::string("plugin_license")] = gr::pmt::Value(std::pmr::string("MIT"));
            m85[std::pmr::string("plugin_name")] = gr::pmt::Value(std::pmr::string("GrRecipes"));
            m85[std::pmr::string("plugin_version")] = gr::pmt::Value(std::pmr::string("2026-09-02"));
            def.definition[std::pmr::string("definition_metadata")] = gr::pmt::Value(std::move(m85));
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
        values[std::pmr::string("modulation_index")] = parameters.modulation_index;
        values[std::pmr::string("channel_bandwidth")] = parameters.channel_bandwidth;
        values[std::pmr::string("lowpass_bandwidth")] = parameters.lowpass_bandwidth;
        values[std::pmr::string("noise_bandwidth")] = parameters.noise_bandwidth;
        values[std::pmr::string("detector")] = std::pmr::string(parameters.detector);
        values[std::pmr::string("preamble_symbols")] = parameters.preamble_symbols;
        auto composite = gr::detail::instantiateBlockFromYamlDefinition(gr::globalPluginLoader(), definition(), values);
        if (!composite.has_value()) {
            return nullptr;
        }
        return graph.addBlock(*composite);
    }
};

} // namespace gr::recipes

#endif // GNURADIO_RECIPES_FSKDEMOD_HPP
