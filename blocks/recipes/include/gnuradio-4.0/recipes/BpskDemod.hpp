// Generated from blocks/recipes/BpskDemod.yaml, the source of truth. Do not edit.
// Regenerate with gr4-recipe-gen. qa_Recipes diffs this file against a fresh emission.
#ifndef GNURADIO_RECIPES_BPSKDEMOD_HPP
#define GNURADIO_RECIPES_BPSKDEMOD_HPP

#include <memory>
#include <string>
#include <utility>

#include <gnuradio-4.0/Graph.hpp>
#include <gnuradio-4.0/Graph_yaml_importer.hpp>
#include <gnuradio-4.0/PluginLoader.hpp>

namespace gr::recipes {

struct BpskDemod {
    struct Parameters {
        // Required parameters are constructor arguments. Omitting one is a compile error.
        // The loader enforces the same requirement at run time.
        Parameters(float sample_rate_, float symbol_rate_) : sample_rate(std::move(sample_rate_)), symbol_rate(std::move(symbol_rate_)) {}
        float sample_rate; // input sample rate in hertz (required)
        float symbol_rate; // symbol rate in hertz (required)
        double frequency_offset = 0.0; // carrier offset from the front end's center in hertz
        std::uint32_t decimation = std::uint32_t{1}; // channel filter decimation, chosen for about four samples per symbol
        double channel_bandwidth = 0.75; // cutoff of the channel filter as a multiple of the symbol rate
        double rolloff = 0.35; // excess bandwidth of the transmit shaping filter, in [0, 1]
        double fll_noise_bandwidth = 0.01; // frequency-locked loop noise bandwidth in Bn*T per sample
        std::uint32_t fll_filter_length = std::uint32_t{45}; // taps in each band-edge filter
        std::string timing_detector = std::string("gardner"); // timing error detector, one of gardner, zero_crossing or early_late
        double timing_noise_bandwidth = 0.002; // closed-loop noise bandwidth of the timing recovery, normalized to the symbol rate
        double costas_noise_bandwidth = 0.01; // carrier phase loop noise bandwidth, normalized to the symbol rate
        double agc_reference_db = 0.0; // target output level of the front end's AGC, in decibels
        double agc_attack_symbols = 256.0; // gain-control time constant while the gain falls, in symbol periods
        double agc_decay_symbols = 512.0; // gain-control time constant while the gain rises, in symbol periods
    };

    [[nodiscard]] static const gr::detail::YamlDefinitionsLoader::Definition& definition() {
        static const gr::detail::YamlDefinitionsLoader::Definition kDefinition = [] {
            gr::detail::YamlDefinitionsLoader::Definition def;
            def.metadata.block_type = "gr::recipes::BpskDemod";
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
            m9[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("carrier offset from the front end's center in hertz"));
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
            m19[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("taps in each band-edge filter"));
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
            m25[std::pmr::string("default")] = gr::pmt::Value(0.01);
            m25[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("carrier phase loop noise bandwidth, normalized to the symbol rate"));
            m25[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("costas_noise_bandwidth"));
            m25[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("float64"));
            e24 = gr::pmt::Value(std::move(m25));
            t3.push_back(std::move(e24));
            gr::pmt::Value e26;
            gr::property_map m27;
            m27[std::pmr::string("default")] = gr::pmt::Value(0.0);
            m27[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("target output level of the front end's AGC, in decibels"));
            m27[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("agc_reference_db"));
            m27[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("float64"));
            e26 = gr::pmt::Value(std::move(m27));
            t3.push_back(std::move(e26));
            gr::pmt::Value e28;
            gr::property_map m29;
            m29[std::pmr::string("default")] = gr::pmt::Value(256.0);
            m29[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("gain-control time constant while the gain falls, in symbol periods"));
            m29[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("agc_attack_symbols"));
            m29[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("float64"));
            e28 = gr::pmt::Value(std::move(m29));
            t3.push_back(std::move(e28));
            gr::pmt::Value e30;
            gr::property_map m31;
            m31[std::pmr::string("default")] = gr::pmt::Value(512.0);
            m31[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("gain-control time constant while the gain rises, in symbol periods"));
            m31[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("agc_decay_symbols"));
            m31[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("float64"));
            e30 = gr::pmt::Value(std::move(m31));
            t3.push_back(std::move(e30));
            m2[std::pmr::string("exported_parameters")] = gr::pmt::Value(std::move(t3));
            gr::property_map m32;
            gr::Tensor<gr::pmt::Value> t33;
            gr::pmt::Value e34;
            gr::property_map m35;
            m35[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::math::Rotator<complex<float32>>"));
            gr::property_map m36;
            m36[std::pmr::string("frequency_shift")] = gr::pmt::Value(std::pmr::string("=-frequency_offset"));
            m36[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("translate"));
            m36[std::pmr::string("sample_rate")] = gr::pmt::Value(std::pmr::string("=sample_rate"));
            m35[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m36));
            e34 = gr::pmt::Value(std::move(m35));
            t33.push_back(std::move(e34));
            gr::pmt::Value e37;
            gr::property_map m38;
            m38[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::filter::DesignedFilter<complex<float32>, float32>"));
            gr::property_map m39;
            m39[std::pmr::string("cutoff")] = gr::pmt::Value(std::pmr::string("=channel_bandwidth * symbol_rate"));
            m39[std::pmr::string("decimation")] = gr::pmt::Value(std::pmr::string("=decimation"));
            m39[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("channel"));
            m39[std::pmr::string("profile")] = gr::pmt::Value(std::pmr::string("lowpass"));
            m39[std::pmr::string("sample_rate")] = gr::pmt::Value(std::pmr::string("=sample_rate"));
            m39[std::pmr::string("transition_width")] = gr::pmt::Value(std::pmr::string("=0.5 * channel_bandwidth * symbol_rate"));
            m38[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m39));
            e37 = gr::pmt::Value(std::move(m38));
            t33.push_back(std::move(e37));
            gr::pmt::Value e40;
            gr::property_map m41;
            m41[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::analog::Agc<complex<float32>>"));
            gr::property_map m42;
            m42[std::pmr::string("attack_s")] = gr::pmt::Value(std::pmr::string("=agc_attack_symbols / symbol_rate"));
            m42[std::pmr::string("decay_s")] = gr::pmt::Value(std::pmr::string("=agc_decay_symbols / symbol_rate"));
            m42[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("agc"));
            m42[std::pmr::string("reference_db")] = gr::pmt::Value(std::pmr::string("=agc_reference_db"));
            m42[std::pmr::string("sample_rate")] = gr::pmt::Value(std::pmr::string("=sample_rate / decimation"));
            m41[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m42));
            e40 = gr::pmt::Value(std::move(m41));
            t33.push_back(std::move(e40));
            gr::pmt::Value e43;
            gr::property_map m44;
            m44[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::sync::FllBandEdge"));
            gr::property_map m45;
            m45[std::pmr::string("filter_length")] = gr::pmt::Value(std::pmr::string("=fll_filter_length"));
            m45[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("fll"));
            m45[std::pmr::string("noise_bandwidth")] = gr::pmt::Value(std::pmr::string("=fll_noise_bandwidth"));
            m45[std::pmr::string("rolloff")] = gr::pmt::Value(std::pmr::string("=rolloff"));
            m45[std::pmr::string("samples_per_symbol")] = gr::pmt::Value(std::pmr::string("=sample_rate / (decimation * symbol_rate)"));
            m44[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m45));
            e43 = gr::pmt::Value(std::move(m44));
            t33.push_back(std::move(e43));
            gr::pmt::Value e46;
            gr::property_map m47;
            m47[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::sync::SymbolSync<complex<float32>>"));
            gr::property_map m48;
            m48[std::pmr::string("constellation")] = gr::pmt::Value(std::pmr::string("bpsk"));
            m48[std::pmr::string("detector")] = gr::pmt::Value(std::pmr::string("=timing_detector"));
            m48[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("timing"));
            m48[std::pmr::string("noise_bandwidth")] = gr::pmt::Value(std::pmr::string("=timing_noise_bandwidth"));
            m48[std::pmr::string("rolloff")] = gr::pmt::Value(std::pmr::string("=rolloff"));
            m48[std::pmr::string("samples_per_symbol")] = gr::pmt::Value(std::pmr::string("=sample_rate / (decimation * symbol_rate)"));
            m47[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m48));
            e46 = gr::pmt::Value(std::move(m47));
            t33.push_back(std::move(e46));
            gr::pmt::Value e49;
            gr::property_map m50;
            m50[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::sync::CostasLoop"));
            gr::property_map m51;
            m51[std::pmr::string("detector_gain")] = gr::pmt::Value(1.0);
            m51[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("costas"));
            m51[std::pmr::string("noise_bandwidth")] = gr::pmt::Value(std::pmr::string("=costas_noise_bandwidth"));
            m51[std::pmr::string("order")] = gr::pmt::Value(std::uint32_t{2});
            m50[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m51));
            e49 = gr::pmt::Value(std::move(m50));
            t33.push_back(std::move(e49));
            gr::pmt::Value e52;
            gr::property_map m53;
            m53[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::math::Real<complex<float32>>"));
            gr::property_map m54;
            m54[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("decision"));
            m53[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m54));
            e52 = gr::pmt::Value(std::move(m53));
            t33.push_back(std::move(e52));
            m32[std::pmr::string("blocks")] = gr::pmt::Value(std::move(t33));
            gr::Tensor<gr::pmt::Value> t55;
            gr::pmt::Value e56;
            gr::Tensor<gr::pmt::Value> t57;
            gr::pmt::Value e58;
            e58 = gr::pmt::Value(std::pmr::string("translate"));
            t57.push_back(std::move(e58));
            gr::pmt::Value e59;
            e59 = gr::pmt::Value(std::int64_t{0});
            t57.push_back(std::move(e59));
            gr::pmt::Value e60;
            e60 = gr::pmt::Value(std::pmr::string("channel"));
            t57.push_back(std::move(e60));
            gr::pmt::Value e61;
            e61 = gr::pmt::Value(std::int64_t{0});
            t57.push_back(std::move(e61));
            e56 = gr::pmt::Value(std::move(t57));
            t55.push_back(std::move(e56));
            gr::pmt::Value e62;
            gr::Tensor<gr::pmt::Value> t63;
            gr::pmt::Value e64;
            e64 = gr::pmt::Value(std::pmr::string("channel"));
            t63.push_back(std::move(e64));
            gr::pmt::Value e65;
            e65 = gr::pmt::Value(std::int64_t{0});
            t63.push_back(std::move(e65));
            gr::pmt::Value e66;
            e66 = gr::pmt::Value(std::pmr::string("agc"));
            t63.push_back(std::move(e66));
            gr::pmt::Value e67;
            e67 = gr::pmt::Value(std::int64_t{0});
            t63.push_back(std::move(e67));
            e62 = gr::pmt::Value(std::move(t63));
            t55.push_back(std::move(e62));
            gr::pmt::Value e68;
            gr::Tensor<gr::pmt::Value> t69;
            gr::pmt::Value e70;
            e70 = gr::pmt::Value(std::pmr::string("agc"));
            t69.push_back(std::move(e70));
            gr::pmt::Value e71;
            e71 = gr::pmt::Value(std::int64_t{0});
            t69.push_back(std::move(e71));
            gr::pmt::Value e72;
            e72 = gr::pmt::Value(std::pmr::string("fll"));
            t69.push_back(std::move(e72));
            gr::pmt::Value e73;
            e73 = gr::pmt::Value(std::int64_t{0});
            t69.push_back(std::move(e73));
            e68 = gr::pmt::Value(std::move(t69));
            t55.push_back(std::move(e68));
            gr::pmt::Value e74;
            gr::Tensor<gr::pmt::Value> t75;
            gr::pmt::Value e76;
            e76 = gr::pmt::Value(std::pmr::string("fll"));
            t75.push_back(std::move(e76));
            gr::pmt::Value e77;
            e77 = gr::pmt::Value(std::int64_t{0});
            t75.push_back(std::move(e77));
            gr::pmt::Value e78;
            e78 = gr::pmt::Value(std::pmr::string("timing"));
            t75.push_back(std::move(e78));
            gr::pmt::Value e79;
            e79 = gr::pmt::Value(std::int64_t{0});
            t75.push_back(std::move(e79));
            e74 = gr::pmt::Value(std::move(t75));
            t55.push_back(std::move(e74));
            gr::pmt::Value e80;
            gr::Tensor<gr::pmt::Value> t81;
            gr::pmt::Value e82;
            e82 = gr::pmt::Value(std::pmr::string("timing"));
            t81.push_back(std::move(e82));
            gr::pmt::Value e83;
            e83 = gr::pmt::Value(std::int64_t{0});
            t81.push_back(std::move(e83));
            gr::pmt::Value e84;
            e84 = gr::pmt::Value(std::pmr::string("costas"));
            t81.push_back(std::move(e84));
            gr::pmt::Value e85;
            e85 = gr::pmt::Value(std::int64_t{0});
            t81.push_back(std::move(e85));
            e80 = gr::pmt::Value(std::move(t81));
            t55.push_back(std::move(e80));
            gr::pmt::Value e86;
            gr::Tensor<gr::pmt::Value> t87;
            gr::pmt::Value e88;
            e88 = gr::pmt::Value(std::pmr::string("costas"));
            t87.push_back(std::move(e88));
            gr::pmt::Value e89;
            e89 = gr::pmt::Value(std::int64_t{0});
            t87.push_back(std::move(e89));
            gr::pmt::Value e90;
            e90 = gr::pmt::Value(std::pmr::string("decision"));
            t87.push_back(std::move(e90));
            gr::pmt::Value e91;
            e91 = gr::pmt::Value(std::int64_t{0});
            t87.push_back(std::move(e91));
            e86 = gr::pmt::Value(std::move(t87));
            t55.push_back(std::move(e86));
            m32[std::pmr::string("connections")] = gr::pmt::Value(std::move(t55));
            gr::Tensor<gr::pmt::Value> t92;
            gr::pmt::Value e93;
            gr::Tensor<gr::pmt::Value> t94;
            gr::pmt::Value e95;
            e95 = gr::pmt::Value(std::pmr::string("translate"));
            t94.push_back(std::move(e95));
            gr::pmt::Value e96;
            e96 = gr::pmt::Value(std::pmr::string("INPUT"));
            t94.push_back(std::move(e96));
            gr::pmt::Value e97;
            e97 = gr::pmt::Value(std::pmr::string("in"));
            t94.push_back(std::move(e97));
            gr::pmt::Value e98;
            e98 = gr::pmt::Value(std::pmr::string("in"));
            t94.push_back(std::move(e98));
            e93 = gr::pmt::Value(std::move(t94));
            t92.push_back(std::move(e93));
            gr::pmt::Value e99;
            gr::Tensor<gr::pmt::Value> t100;
            gr::pmt::Value e101;
            e101 = gr::pmt::Value(std::pmr::string("decision"));
            t100.push_back(std::move(e101));
            gr::pmt::Value e102;
            e102 = gr::pmt::Value(std::pmr::string("OUTPUT"));
            t100.push_back(std::move(e102));
            gr::pmt::Value e103;
            e103 = gr::pmt::Value(std::pmr::string("out"));
            t100.push_back(std::move(e103));
            gr::pmt::Value e104;
            e104 = gr::pmt::Value(std::pmr::string("out"));
            t100.push_back(std::move(e104));
            e99 = gr::pmt::Value(std::move(t100));
            t92.push_back(std::move(e99));
            m32[std::pmr::string("exported_ports")] = gr::pmt::Value(std::move(t92));
            m2[std::pmr::string("graph")] = gr::pmt::Value(std::move(m32));
            m2[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("SUBGRAPH"));
            gr::property_map m105;
            m105[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("bpsk_demod"));
            m2[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m105));
            e1 = gr::pmt::Value(std::move(m2));
            t0.push_back(std::move(e1));
            def.definition[std::pmr::string("blocks")] = gr::pmt::Value(std::move(t0));
            gr::property_map m106;
            m106[std::pmr::string("block_type")] = gr::pmt::Value(std::pmr::string("gr::recipes::BpskDemod"));
            m106[std::pmr::string("plugin_author")] = gr::pmt::Value(std::pmr::string("gnuradio4 recipes"));
            m106[std::pmr::string("plugin_license")] = gr::pmt::Value(std::pmr::string("MIT"));
            m106[std::pmr::string("plugin_name")] = gr::pmt::Value(std::pmr::string("GrRecipes"));
            m106[std::pmr::string("plugin_version")] = gr::pmt::Value(std::pmr::string("2026-09-02"));
            def.definition[std::pmr::string("definition_metadata")] = gr::pmt::Value(std::move(m106));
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
        values[std::pmr::string("costas_noise_bandwidth")] = parameters.costas_noise_bandwidth;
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

#endif // GNURADIO_RECIPES_BPSKDEMOD_HPP
