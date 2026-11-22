// Generated from blocks/recipes/BpskFrontEnd.yaml, the source of truth. Do not edit.
// Regenerate with gr4-recipe-gen. qa_Recipes diffs this file against a fresh emission.
#ifndef GNURADIO_RECIPES_BPSKFRONTEND_HPP
#define GNURADIO_RECIPES_BPSKFRONTEND_HPP

#include <memory>
#include <string>
#include <utility>

#include <gnuradio-4.0/Graph.hpp>
#include <gnuradio-4.0/Graph_yaml_importer.hpp>
#include <gnuradio-4.0/PluginLoader.hpp>

namespace gr::recipes {

struct BpskFrontEnd {
    struct Parameters {
        // Required parameters are constructor arguments. Omitting one is a compile error.
        // The loader enforces the same requirement at run time.
        Parameters(float sample_rate_, float symbol_rate_) : sample_rate(std::move(sample_rate_)), symbol_rate(std::move(symbol_rate_)) {}
        float sample_rate; // input sample rate in hertz (required)
        float symbol_rate; // symbol rate in hertz (required)
        double frequency_offset = 0.0; // carrier offset from center in hertz (0 leaves the tuner inert)
        std::uint32_t decimation = std::uint32_t{1}; // channel filter decimation, chosen for about four samples per symbol
        double channel_bandwidth = 0.75; // cutoff of the channel filter as a multiple of the symbol rate
        double rolloff = 0.35; // excess bandwidth of the transmit shaping filter, in [0, 1]
        double fll_noise_bandwidth = 0.01; // frequency-locked loop noise bandwidth in Bn*T per sample
        std::uint32_t fll_filter_length = std::uint32_t{45}; // taps in each band-edge filter, useful from 30 to 70
        std::string timing_detector = std::string("gardner"); // timing error detector, one of gardner, zero_crossing or early_late
        double timing_noise_bandwidth = 0.002; // closed-loop noise bandwidth of the timing recovery, normalized to the symbol rate
        double agc_reference_db = 0.0; // AGC target output level in decibels
        double agc_attack_symbols = 256.0; // gain-control time constant while the gain falls, in symbol periods
        double agc_decay_symbols = 512.0; // gain-control time constant while the gain rises, in symbol periods
    };

    [[nodiscard]] static const gr::detail::YamlDefinitionsLoader::Definition& definition() {
        static const gr::detail::YamlDefinitionsLoader::Definition kDefinition = [] {
            gr::detail::YamlDefinitionsLoader::Definition def;
            def.metadata.block_type = "gr::recipes::BpskFrontEnd";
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
            m9[std::pmr::string("default")] = gr::pmt::Value(0.0);
            m9[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("carrier offset from center in hertz (0 leaves the tuner inert)"));
            m9[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("frequency_offset"));
            m9[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("float64"));
            e8 = gr::pmt::Value(std::move(m9));
            t3.push_back(std::move(e8));
            gr::pmt::Value e10;
            gr::property_map m11;
            m11[std::pmr::string("default")] = gr::pmt::Value(std::uint32_t{1});
            m11[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("channel filter decimation, chosen for about four samples per symbol"));
            m11[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("decimation"));
            m11[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("uint32"));
            e10 = gr::pmt::Value(std::move(m11));
            t3.push_back(std::move(e10));
            gr::pmt::Value e12;
            gr::property_map m13;
            m13[std::pmr::string("default")] = gr::pmt::Value(0.75);
            m13[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("cutoff of the channel filter as a multiple of the symbol rate"));
            m13[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("channel_bandwidth"));
            m13[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("float64"));
            e12 = gr::pmt::Value(std::move(m13));
            t3.push_back(std::move(e12));
            gr::pmt::Value e14;
            gr::property_map m15;
            m15[std::pmr::string("default")] = gr::pmt::Value(0.35);
            m15[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("excess bandwidth of the transmit shaping filter, in [0, 1]"));
            m15[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("rolloff"));
            m15[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("float64"));
            e14 = gr::pmt::Value(std::move(m15));
            t3.push_back(std::move(e14));
            gr::pmt::Value e16;
            gr::property_map m17;
            m17[std::pmr::string("default")] = gr::pmt::Value(0.01);
            m17[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("frequency-locked loop noise bandwidth in Bn*T per sample"));
            m17[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("fll_noise_bandwidth"));
            m17[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("float64"));
            e16 = gr::pmt::Value(std::move(m17));
            t3.push_back(std::move(e16));
            gr::pmt::Value e18;
            gr::property_map m19;
            m19[std::pmr::string("default")] = gr::pmt::Value(std::uint32_t{45});
            m19[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("taps in each band-edge filter, useful from 30 to 70"));
            m19[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("fll_filter_length"));
            m19[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("uint32"));
            e18 = gr::pmt::Value(std::move(m19));
            t3.push_back(std::move(e18));
            gr::pmt::Value e20;
            gr::property_map m21;
            m21[std::pmr::string("default")] = gr::pmt::Value(std::pmr::string("gardner"));
            m21[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("timing error detector, one of gardner, zero_crossing or early_late"));
            m21[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("timing_detector"));
            m21[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("string"));
            e20 = gr::pmt::Value(std::move(m21));
            t3.push_back(std::move(e20));
            gr::pmt::Value e22;
            gr::property_map m23;
            m23[std::pmr::string("default")] = gr::pmt::Value(0.002);
            m23[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("closed-loop noise bandwidth of the timing recovery, normalized to the symbol rate"));
            m23[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("timing_noise_bandwidth"));
            m23[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("float64"));
            e22 = gr::pmt::Value(std::move(m23));
            t3.push_back(std::move(e22));
            gr::pmt::Value e24;
            gr::property_map m25;
            m25[std::pmr::string("default")] = gr::pmt::Value(0.0);
            m25[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("AGC target output level in decibels"));
            m25[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("agc_reference_db"));
            m25[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("float64"));
            e24 = gr::pmt::Value(std::move(m25));
            t3.push_back(std::move(e24));
            gr::pmt::Value e26;
            gr::property_map m27;
            m27[std::pmr::string("default")] = gr::pmt::Value(256.0);
            m27[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("gain-control time constant while the gain falls, in symbol periods"));
            m27[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("agc_attack_symbols"));
            m27[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("float64"));
            e26 = gr::pmt::Value(std::move(m27));
            t3.push_back(std::move(e26));
            gr::pmt::Value e28;
            gr::property_map m29;
            m29[std::pmr::string("default")] = gr::pmt::Value(512.0);
            m29[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("gain-control time constant while the gain rises, in symbol periods"));
            m29[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("agc_decay_symbols"));
            m29[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("float64"));
            e28 = gr::pmt::Value(std::move(m29));
            t3.push_back(std::move(e28));
            m2[std::pmr::string("exported_parameters")] = gr::pmt::Value(std::move(t3));
            gr::property_map m30;
            gr::Tensor<gr::pmt::Value> t31;
            gr::pmt::Value e32;
            gr::property_map m33;
            m33[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::math::Rotator<complex<float32>>"));
            gr::property_map m34;
            m34[std::pmr::string("frequency_shift")] = gr::pmt::Value(std::pmr::string("=-frequency_offset"));
            m34[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("translate"));
            m34[std::pmr::string("sample_rate")] = gr::pmt::Value(std::pmr::string("=sample_rate"));
            m33[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m34));
            e32 = gr::pmt::Value(std::move(m33));
            t31.push_back(std::move(e32));
            gr::pmt::Value e35;
            gr::property_map m36;
            m36[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::filter::DesignedFilter<complex<float32>, float32>"));
            gr::property_map m37;
            m37[std::pmr::string("cutoff")] = gr::pmt::Value(std::pmr::string("=channel_bandwidth * symbol_rate"));
            m37[std::pmr::string("decimation")] = gr::pmt::Value(std::pmr::string("=decimation"));
            m37[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("channel"));
            m37[std::pmr::string("profile")] = gr::pmt::Value(std::pmr::string("lowpass"));
            m37[std::pmr::string("sample_rate")] = gr::pmt::Value(std::pmr::string("=sample_rate"));
            m37[std::pmr::string("transition_width")] = gr::pmt::Value(std::pmr::string("=0.5 * channel_bandwidth * symbol_rate"));
            m36[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m37));
            e35 = gr::pmt::Value(std::move(m36));
            t31.push_back(std::move(e35));
            gr::pmt::Value e38;
            gr::property_map m39;
            m39[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::analog::Agc<complex<float32>>"));
            gr::property_map m40;
            m40[std::pmr::string("attack_s")] = gr::pmt::Value(std::pmr::string("=agc_attack_symbols / symbol_rate"));
            m40[std::pmr::string("decay_s")] = gr::pmt::Value(std::pmr::string("=agc_decay_symbols / symbol_rate"));
            m40[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("agc"));
            m40[std::pmr::string("reference_db")] = gr::pmt::Value(std::pmr::string("=agc_reference_db"));
            m40[std::pmr::string("sample_rate")] = gr::pmt::Value(std::pmr::string("=sample_rate / decimation"));
            m39[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m40));
            e38 = gr::pmt::Value(std::move(m39));
            t31.push_back(std::move(e38));
            gr::pmt::Value e41;
            gr::property_map m42;
            m42[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::sync::FllBandEdge"));
            gr::property_map m43;
            m43[std::pmr::string("filter_length")] = gr::pmt::Value(std::pmr::string("=fll_filter_length"));
            m43[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("fll"));
            m43[std::pmr::string("noise_bandwidth")] = gr::pmt::Value(std::pmr::string("=fll_noise_bandwidth"));
            m43[std::pmr::string("rolloff")] = gr::pmt::Value(std::pmr::string("=rolloff"));
            m43[std::pmr::string("samples_per_symbol")] = gr::pmt::Value(std::pmr::string("=sample_rate / (decimation * symbol_rate)"));
            m42[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m43));
            e41 = gr::pmt::Value(std::move(m42));
            t31.push_back(std::move(e41));
            gr::pmt::Value e44;
            gr::property_map m45;
            m45[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::sync::SymbolSync<complex<float32>>"));
            gr::property_map m46;
            m46[std::pmr::string("constellation")] = gr::pmt::Value(std::pmr::string("bpsk"));
            m46[std::pmr::string("detector")] = gr::pmt::Value(std::pmr::string("=timing_detector"));
            m46[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("timing"));
            m46[std::pmr::string("noise_bandwidth")] = gr::pmt::Value(std::pmr::string("=timing_noise_bandwidth"));
            m46[std::pmr::string("rolloff")] = gr::pmt::Value(std::pmr::string("=rolloff"));
            m46[std::pmr::string("samples_per_symbol")] = gr::pmt::Value(std::pmr::string("=sample_rate / (decimation * symbol_rate)"));
            m45[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m46));
            e44 = gr::pmt::Value(std::move(m45));
            t31.push_back(std::move(e44));
            m30[std::pmr::string("blocks")] = gr::pmt::Value(std::move(t31));
            gr::Tensor<gr::pmt::Value> t47;
            gr::pmt::Value e48;
            gr::Tensor<gr::pmt::Value> t49;
            gr::pmt::Value e50;
            e50 = gr::pmt::Value(std::pmr::string("translate"));
            t49.push_back(std::move(e50));
            gr::pmt::Value e51;
            e51 = gr::pmt::Value(std::int64_t{0});
            t49.push_back(std::move(e51));
            gr::pmt::Value e52;
            e52 = gr::pmt::Value(std::pmr::string("channel"));
            t49.push_back(std::move(e52));
            gr::pmt::Value e53;
            e53 = gr::pmt::Value(std::int64_t{0});
            t49.push_back(std::move(e53));
            e48 = gr::pmt::Value(std::move(t49));
            t47.push_back(std::move(e48));
            gr::pmt::Value e54;
            gr::Tensor<gr::pmt::Value> t55;
            gr::pmt::Value e56;
            e56 = gr::pmt::Value(std::pmr::string("channel"));
            t55.push_back(std::move(e56));
            gr::pmt::Value e57;
            e57 = gr::pmt::Value(std::int64_t{0});
            t55.push_back(std::move(e57));
            gr::pmt::Value e58;
            e58 = gr::pmt::Value(std::pmr::string("agc"));
            t55.push_back(std::move(e58));
            gr::pmt::Value e59;
            e59 = gr::pmt::Value(std::int64_t{0});
            t55.push_back(std::move(e59));
            e54 = gr::pmt::Value(std::move(t55));
            t47.push_back(std::move(e54));
            gr::pmt::Value e60;
            gr::Tensor<gr::pmt::Value> t61;
            gr::pmt::Value e62;
            e62 = gr::pmt::Value(std::pmr::string("agc"));
            t61.push_back(std::move(e62));
            gr::pmt::Value e63;
            e63 = gr::pmt::Value(std::int64_t{0});
            t61.push_back(std::move(e63));
            gr::pmt::Value e64;
            e64 = gr::pmt::Value(std::pmr::string("fll"));
            t61.push_back(std::move(e64));
            gr::pmt::Value e65;
            e65 = gr::pmt::Value(std::int64_t{0});
            t61.push_back(std::move(e65));
            e60 = gr::pmt::Value(std::move(t61));
            t47.push_back(std::move(e60));
            gr::pmt::Value e66;
            gr::Tensor<gr::pmt::Value> t67;
            gr::pmt::Value e68;
            e68 = gr::pmt::Value(std::pmr::string("fll"));
            t67.push_back(std::move(e68));
            gr::pmt::Value e69;
            e69 = gr::pmt::Value(std::int64_t{0});
            t67.push_back(std::move(e69));
            gr::pmt::Value e70;
            e70 = gr::pmt::Value(std::pmr::string("timing"));
            t67.push_back(std::move(e70));
            gr::pmt::Value e71;
            e71 = gr::pmt::Value(std::int64_t{0});
            t67.push_back(std::move(e71));
            e66 = gr::pmt::Value(std::move(t67));
            t47.push_back(std::move(e66));
            m30[std::pmr::string("connections")] = gr::pmt::Value(std::move(t47));
            gr::Tensor<gr::pmt::Value> t72;
            gr::pmt::Value e73;
            gr::Tensor<gr::pmt::Value> t74;
            gr::pmt::Value e75;
            e75 = gr::pmt::Value(std::pmr::string("translate"));
            t74.push_back(std::move(e75));
            gr::pmt::Value e76;
            e76 = gr::pmt::Value(std::pmr::string("INPUT"));
            t74.push_back(std::move(e76));
            gr::pmt::Value e77;
            e77 = gr::pmt::Value(std::pmr::string("in"));
            t74.push_back(std::move(e77));
            gr::pmt::Value e78;
            e78 = gr::pmt::Value(std::pmr::string("in"));
            t74.push_back(std::move(e78));
            e73 = gr::pmt::Value(std::move(t74));
            t72.push_back(std::move(e73));
            gr::pmt::Value e79;
            gr::Tensor<gr::pmt::Value> t80;
            gr::pmt::Value e81;
            e81 = gr::pmt::Value(std::pmr::string("timing"));
            t80.push_back(std::move(e81));
            gr::pmt::Value e82;
            e82 = gr::pmt::Value(std::pmr::string("OUTPUT"));
            t80.push_back(std::move(e82));
            gr::pmt::Value e83;
            e83 = gr::pmt::Value(std::pmr::string("out"));
            t80.push_back(std::move(e83));
            gr::pmt::Value e84;
            e84 = gr::pmt::Value(std::pmr::string("out"));
            t80.push_back(std::move(e84));
            e79 = gr::pmt::Value(std::move(t80));
            t72.push_back(std::move(e79));
            m30[std::pmr::string("exported_ports")] = gr::pmt::Value(std::move(t72));
            m2[std::pmr::string("graph")] = gr::pmt::Value(std::move(m30));
            m2[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("SUBGRAPH"));
            gr::property_map m85;
            m85[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("bpsk_front_end"));
            m2[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m85));
            e1 = gr::pmt::Value(std::move(m2));
            t0.push_back(std::move(e1));
            def.definition[std::pmr::string("blocks")] = gr::pmt::Value(std::move(t0));
            gr::property_map m86;
            m86[std::pmr::string("block_type")] = gr::pmt::Value(std::pmr::string("gr::recipes::BpskFrontEnd"));
            m86[std::pmr::string("plugin_author")] = gr::pmt::Value(std::pmr::string("gnuradio4 recipes"));
            m86[std::pmr::string("plugin_license")] = gr::pmt::Value(std::pmr::string("MIT"));
            m86[std::pmr::string("plugin_name")] = gr::pmt::Value(std::pmr::string("GrRecipes"));
            m86[std::pmr::string("plugin_version")] = gr::pmt::Value(std::pmr::string("2026-09-02"));
            def.definition[std::pmr::string("definition_metadata")] = gr::pmt::Value(std::move(m86));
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
        values[std::pmr::string("frequency_offset")] = parameters.frequency_offset;
        values[std::pmr::string("decimation")] = parameters.decimation;
        values[std::pmr::string("channel_bandwidth")] = parameters.channel_bandwidth;
        values[std::pmr::string("rolloff")] = parameters.rolloff;
        values[std::pmr::string("fll_noise_bandwidth")] = parameters.fll_noise_bandwidth;
        values[std::pmr::string("fll_filter_length")] = parameters.fll_filter_length;
        values[std::pmr::string("timing_detector")] = std::pmr::string(parameters.timing_detector);
        values[std::pmr::string("timing_noise_bandwidth")] = parameters.timing_noise_bandwidth;
        values[std::pmr::string("agc_reference_db")] = parameters.agc_reference_db;
        values[std::pmr::string("agc_attack_symbols")] = parameters.agc_attack_symbols;
        values[std::pmr::string("agc_decay_symbols")] = parameters.agc_decay_symbols;
        auto composite = gr::detail::instantiateBlockFromYamlDefinition(gr::globalPluginLoader(), definition(), values);
        if (!composite.has_value()) {
            return nullptr;
        }
        return graph.addBlock(*composite);
    }
};

} // namespace gr::recipes

#endif // GNURADIO_RECIPES_BPSKFRONTEND_HPP
