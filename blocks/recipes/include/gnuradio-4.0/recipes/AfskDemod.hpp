// Generated from blocks/recipes/AfskDemod.yaml, the source of truth. Do not edit.
// Regenerate with gr4-recipe-gen. qa_Recipes diffs this file against a fresh emission.
#ifndef GNURADIO_RECIPES_AFSKDEMOD_HPP
#define GNURADIO_RECIPES_AFSKDEMOD_HPP

#include <memory>
#include <string>
#include <utility>

#include <gnuradio-4.0/Graph.hpp>
#include <gnuradio-4.0/Graph_yaml_importer.hpp>
#include <gnuradio-4.0/PluginLoader.hpp>

namespace gr::recipes {

struct AfskDemod {
    struct Parameters {
        // Required parameters are constructor arguments. Omitting one is a compile error.
        // The loader enforces the same requirement at run time.
        Parameters(float sample_rate_, float symbol_rate_, double mark_hz_, double space_hz_) : sample_rate(std::move(sample_rate_)), symbol_rate(std::move(symbol_rate_)), mark_hz(std::move(mark_hz_)), space_hz(std::move(space_hz_)) {}
        float sample_rate; // input audio sample rate in hertz (required)
        float symbol_rate; // symbol rate in hertz (required)
        double mark_hz; // tone carrying a one, in hertz (required)
        double space_hz; // tone carrying a zero, in hertz (required)
        std::uint32_t decimation = std::uint32_t{1}; // channel filter decimation, chosen for about eight samples per symbol
        std::uint32_t hilbert_taps = std::uint32_t{127}; // length of the Hilbert transformer, odd
        double channel_bandwidth = 0.9167; // pre-discriminator filter cutoff as a multiple of the symbol rate
        double lowpass_bandwidth = 0.5; // post-discriminator lowpass cutoff in multiples of the symbol rate
        double noise_bandwidth = 0.002; // closed-loop noise bandwidth of the timing recovery, normalized to the symbol rate
        std::string detector = std::string("gardner"); // timing error detector: mueller_muller, modified_mueller_muller, zero_crossing, gardner, early_late, signal_times_slope_ml or signum_times_slope_ml
    };

    [[nodiscard]] static const gr::detail::YamlDefinitionsLoader::Definition& definition() {
        static const gr::detail::YamlDefinitionsLoader::Definition kDefinition = [] {
            gr::detail::YamlDefinitionsLoader::Definition def;
            def.metadata.block_type = "gr::recipes::AfskDemod";
            gr::Tensor<gr::pmt::Value> t0;
            gr::pmt::Value e1;
            gr::property_map m2;
            gr::Tensor<gr::pmt::Value> t3;
            gr::pmt::Value e4;
            gr::property_map m5;
            m5[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("input audio sample rate in hertz (required)"));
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
            m9[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("tone carrying a one, in hertz (required)"));
            m9[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("mark_hz"));
            m9[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("float64"));
            e8 = gr::pmt::Value(std::move(m9));
            t3.push_back(std::move(e8));
            gr::pmt::Value e10;
            gr::property_map m11;
            m11[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("tone carrying a zero, in hertz (required)"));
            m11[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("space_hz"));
            m11[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("float64"));
            e10 = gr::pmt::Value(std::move(m11));
            t3.push_back(std::move(e10));
            gr::pmt::Value e12;
            gr::property_map m13;
            m13[std::pmr::string("default")] = gr::pmt::Value(std::uint32_t{1});
            m13[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("channel filter decimation, chosen for about eight samples per symbol"));
            m13[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("decimation"));
            m13[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("uint32"));
            e12 = gr::pmt::Value(std::move(m13));
            t3.push_back(std::move(e12));
            gr::pmt::Value e14;
            gr::property_map m15;
            m15[std::pmr::string("default")] = gr::pmt::Value(std::uint32_t{127});
            m15[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("length of the Hilbert transformer, odd"));
            m15[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("hilbert_taps"));
            m15[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("uint32"));
            e14 = gr::pmt::Value(std::move(m15));
            t3.push_back(std::move(e14));
            gr::pmt::Value e16;
            gr::property_map m17;
            m17[std::pmr::string("default")] = gr::pmt::Value(0.9167);
            m17[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("pre-discriminator filter cutoff as a multiple of the symbol rate"));
            m17[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("channel_bandwidth"));
            m17[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("float64"));
            e16 = gr::pmt::Value(std::move(m17));
            t3.push_back(std::move(e16));
            gr::pmt::Value e18;
            gr::property_map m19;
            m19[std::pmr::string("default")] = gr::pmt::Value(0.5);
            m19[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("post-discriminator lowpass cutoff in multiples of the symbol rate"));
            m19[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("lowpass_bandwidth"));
            m19[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("float64"));
            e18 = gr::pmt::Value(std::move(m19));
            t3.push_back(std::move(e18));
            gr::pmt::Value e20;
            gr::property_map m21;
            m21[std::pmr::string("default")] = gr::pmt::Value(0.002);
            m21[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("closed-loop noise bandwidth of the timing recovery, normalized to the symbol rate"));
            m21[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("noise_bandwidth"));
            m21[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("float64"));
            e20 = gr::pmt::Value(std::move(m21));
            t3.push_back(std::move(e20));
            gr::pmt::Value e22;
            gr::property_map m23;
            m23[std::pmr::string("default")] = gr::pmt::Value(std::pmr::string("gardner"));
            m23[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("timing error detector: mueller_muller, modified_mueller_muller, zero_crossing, gardner, early_late, signal_times_slope_ml or signum_times_slope_ml"));
            m23[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("detector"));
            m23[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("string"));
            e22 = gr::pmt::Value(std::move(m23));
            t3.push_back(std::move(e22));
            m2[std::pmr::string("exported_parameters")] = gr::pmt::Value(std::move(t3));
            gr::property_map m24;
            gr::Tensor<gr::pmt::Value> t25;
            gr::pmt::Value e26;
            gr::property_map m27;
            m27[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::basic::SampleDelay<float32>"));
            gr::property_map m28;
            m28[std::pmr::string("delay")] = gr::pmt::Value(std::uint32_t{0});
            m28[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("split"));
            m27[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m28));
            e26 = gr::pmt::Value(std::move(m27));
            t25.push_back(std::move(e26));
            gr::pmt::Value e29;
            gr::property_map m30;
            m30[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::filter::DesignedFilter<float32, float32>"));
            gr::property_map m31;
            m31[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("hilbert"));
            m31[std::pmr::string("profile")] = gr::pmt::Value(std::pmr::string("hilbert"));
            m31[std::pmr::string("sample_rate")] = gr::pmt::Value(std::pmr::string("=sample_rate"));
            m31[std::pmr::string("taps")] = gr::pmt::Value(std::pmr::string("=hilbert_taps"));
            m30[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m31));
            e29 = gr::pmt::Value(std::move(m30));
            t25.push_back(std::move(e29));
            gr::pmt::Value e32;
            gr::property_map m33;
            m33[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::basic::SampleDelay<float32>"));
            gr::property_map m34;
            m34[std::pmr::string("delay")] = gr::pmt::Value(std::pmr::string("=(hilbert_taps - 1) / 2"));
            m34[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("delay"));
            m33[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m34));
            e32 = gr::pmt::Value(std::move(m33));
            t25.push_back(std::move(e32));
            gr::pmt::Value e35;
            gr::property_map m36;
            m36[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::basic::RealImagToComplex<float32>"));
            gr::property_map m37;
            m37[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("analytic"));
            m36[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m37));
            e35 = gr::pmt::Value(std::move(m36));
            t25.push_back(std::move(e35));
            gr::pmt::Value e38;
            gr::property_map m39;
            m39[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::math::Rotator<complex<float32>>"));
            gr::property_map m40;
            m40[std::pmr::string("frequency_shift")] = gr::pmt::Value(std::pmr::string("=-(mark_hz + space_hz) / 2"));
            m40[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("translate"));
            m40[std::pmr::string("sample_rate")] = gr::pmt::Value(std::pmr::string("=sample_rate"));
            m39[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m40));
            e38 = gr::pmt::Value(std::move(m39));
            t25.push_back(std::move(e38));
            gr::pmt::Value e41;
            gr::property_map m42;
            m42[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::filter::DesignedFilter<complex<float32>, float32>"));
            gr::property_map m43;
            m43[std::pmr::string("cutoff")] = gr::pmt::Value(std::pmr::string("=channel_bandwidth * symbol_rate"));
            m43[std::pmr::string("decimation")] = gr::pmt::Value(std::pmr::string("=decimation"));
            m43[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("channel"));
            m43[std::pmr::string("profile")] = gr::pmt::Value(std::pmr::string("lowpass"));
            m43[std::pmr::string("sample_rate")] = gr::pmt::Value(std::pmr::string("=sample_rate"));
            m43[std::pmr::string("transition_width")] = gr::pmt::Value(std::pmr::string("=0.5 * channel_bandwidth * symbol_rate"));
            m42[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m43));
            e41 = gr::pmt::Value(std::move(m42));
            t25.push_back(std::move(e41));
            gr::pmt::Value e44;
            gr::property_map m45;
            m45[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::analog::QuadratureDemod<float32>"));
            gr::property_map m46;
            m46[std::pmr::string("gain")] = gr::pmt::Value(std::pmr::string("=sample_rate / (decimation * pi * (mark_hz - space_hz))"));
            m46[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("discriminator"));
            m45[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m46));
            e44 = gr::pmt::Value(std::move(m45));
            t25.push_back(std::move(e44));
            gr::pmt::Value e47;
            gr::property_map m48;
            m48[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::filter::DesignedFilter<float32, float32>"));
            gr::property_map m49;
            m49[std::pmr::string("cutoff")] = gr::pmt::Value(std::pmr::string("=lowpass_bandwidth * symbol_rate"));
            m49[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("lowpass"));
            m49[std::pmr::string("profile")] = gr::pmt::Value(std::pmr::string("lowpass"));
            m49[std::pmr::string("sample_rate")] = gr::pmt::Value(std::pmr::string("=sample_rate / decimation"));
            m49[std::pmr::string("transition_width")] = gr::pmt::Value(std::pmr::string("=0.5 * lowpass_bandwidth * symbol_rate"));
            m48[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m49));
            e47 = gr::pmt::Value(std::move(m48));
            t25.push_back(std::move(e47));
            gr::pmt::Value e50;
            gr::property_map m51;
            m51[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::sync::SymbolSync<float32>"));
            gr::property_map m52;
            m52[std::pmr::string("detector")] = gr::pmt::Value(std::pmr::string("=detector"));
            m52[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("timing"));
            m52[std::pmr::string("noise_bandwidth")] = gr::pmt::Value(std::pmr::string("=noise_bandwidth"));
            m52[std::pmr::string("samples_per_symbol")] = gr::pmt::Value(std::pmr::string("=sample_rate / (decimation * symbol_rate)"));
            m51[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m52));
            e50 = gr::pmt::Value(std::move(m51));
            t25.push_back(std::move(e50));
            m24[std::pmr::string("blocks")] = gr::pmt::Value(std::move(t25));
            gr::Tensor<gr::pmt::Value> t53;
            gr::pmt::Value e54;
            gr::Tensor<gr::pmt::Value> t55;
            gr::pmt::Value e56;
            e56 = gr::pmt::Value(std::pmr::string("split"));
            t55.push_back(std::move(e56));
            gr::pmt::Value e57;
            e57 = gr::pmt::Value(std::int64_t{0});
            t55.push_back(std::move(e57));
            gr::pmt::Value e58;
            e58 = gr::pmt::Value(std::pmr::string("hilbert"));
            t55.push_back(std::move(e58));
            gr::pmt::Value e59;
            e59 = gr::pmt::Value(std::int64_t{0});
            t55.push_back(std::move(e59));
            e54 = gr::pmt::Value(std::move(t55));
            t53.push_back(std::move(e54));
            gr::pmt::Value e60;
            gr::Tensor<gr::pmt::Value> t61;
            gr::pmt::Value e62;
            e62 = gr::pmt::Value(std::pmr::string("split"));
            t61.push_back(std::move(e62));
            gr::pmt::Value e63;
            e63 = gr::pmt::Value(std::int64_t{0});
            t61.push_back(std::move(e63));
            gr::pmt::Value e64;
            e64 = gr::pmt::Value(std::pmr::string("delay"));
            t61.push_back(std::move(e64));
            gr::pmt::Value e65;
            e65 = gr::pmt::Value(std::int64_t{0});
            t61.push_back(std::move(e65));
            e60 = gr::pmt::Value(std::move(t61));
            t53.push_back(std::move(e60));
            gr::pmt::Value e66;
            gr::Tensor<gr::pmt::Value> t67;
            gr::pmt::Value e68;
            e68 = gr::pmt::Value(std::pmr::string("delay"));
            t67.push_back(std::move(e68));
            gr::pmt::Value e69;
            e69 = gr::pmt::Value(std::int64_t{0});
            t67.push_back(std::move(e69));
            gr::pmt::Value e70;
            e70 = gr::pmt::Value(std::pmr::string("analytic"));
            t67.push_back(std::move(e70));
            gr::pmt::Value e71;
            e71 = gr::pmt::Value(std::int64_t{0});
            t67.push_back(std::move(e71));
            e66 = gr::pmt::Value(std::move(t67));
            t53.push_back(std::move(e66));
            gr::pmt::Value e72;
            gr::Tensor<gr::pmt::Value> t73;
            gr::pmt::Value e74;
            e74 = gr::pmt::Value(std::pmr::string("hilbert"));
            t73.push_back(std::move(e74));
            gr::pmt::Value e75;
            e75 = gr::pmt::Value(std::int64_t{0});
            t73.push_back(std::move(e75));
            gr::pmt::Value e76;
            e76 = gr::pmt::Value(std::pmr::string("analytic"));
            t73.push_back(std::move(e76));
            gr::pmt::Value e77;
            e77 = gr::pmt::Value(std::int64_t{1});
            t73.push_back(std::move(e77));
            e72 = gr::pmt::Value(std::move(t73));
            t53.push_back(std::move(e72));
            gr::pmt::Value e78;
            gr::Tensor<gr::pmt::Value> t79;
            gr::pmt::Value e80;
            e80 = gr::pmt::Value(std::pmr::string("analytic"));
            t79.push_back(std::move(e80));
            gr::pmt::Value e81;
            e81 = gr::pmt::Value(std::int64_t{0});
            t79.push_back(std::move(e81));
            gr::pmt::Value e82;
            e82 = gr::pmt::Value(std::pmr::string("translate"));
            t79.push_back(std::move(e82));
            gr::pmt::Value e83;
            e83 = gr::pmt::Value(std::int64_t{0});
            t79.push_back(std::move(e83));
            e78 = gr::pmt::Value(std::move(t79));
            t53.push_back(std::move(e78));
            gr::pmt::Value e84;
            gr::Tensor<gr::pmt::Value> t85;
            gr::pmt::Value e86;
            e86 = gr::pmt::Value(std::pmr::string("translate"));
            t85.push_back(std::move(e86));
            gr::pmt::Value e87;
            e87 = gr::pmt::Value(std::int64_t{0});
            t85.push_back(std::move(e87));
            gr::pmt::Value e88;
            e88 = gr::pmt::Value(std::pmr::string("channel"));
            t85.push_back(std::move(e88));
            gr::pmt::Value e89;
            e89 = gr::pmt::Value(std::int64_t{0});
            t85.push_back(std::move(e89));
            e84 = gr::pmt::Value(std::move(t85));
            t53.push_back(std::move(e84));
            gr::pmt::Value e90;
            gr::Tensor<gr::pmt::Value> t91;
            gr::pmt::Value e92;
            e92 = gr::pmt::Value(std::pmr::string("channel"));
            t91.push_back(std::move(e92));
            gr::pmt::Value e93;
            e93 = gr::pmt::Value(std::int64_t{0});
            t91.push_back(std::move(e93));
            gr::pmt::Value e94;
            e94 = gr::pmt::Value(std::pmr::string("discriminator"));
            t91.push_back(std::move(e94));
            gr::pmt::Value e95;
            e95 = gr::pmt::Value(std::int64_t{0});
            t91.push_back(std::move(e95));
            e90 = gr::pmt::Value(std::move(t91));
            t53.push_back(std::move(e90));
            gr::pmt::Value e96;
            gr::Tensor<gr::pmt::Value> t97;
            gr::pmt::Value e98;
            e98 = gr::pmt::Value(std::pmr::string("discriminator"));
            t97.push_back(std::move(e98));
            gr::pmt::Value e99;
            e99 = gr::pmt::Value(std::int64_t{0});
            t97.push_back(std::move(e99));
            gr::pmt::Value e100;
            e100 = gr::pmt::Value(std::pmr::string("lowpass"));
            t97.push_back(std::move(e100));
            gr::pmt::Value e101;
            e101 = gr::pmt::Value(std::int64_t{0});
            t97.push_back(std::move(e101));
            e96 = gr::pmt::Value(std::move(t97));
            t53.push_back(std::move(e96));
            gr::pmt::Value e102;
            gr::Tensor<gr::pmt::Value> t103;
            gr::pmt::Value e104;
            e104 = gr::pmt::Value(std::pmr::string("lowpass"));
            t103.push_back(std::move(e104));
            gr::pmt::Value e105;
            e105 = gr::pmt::Value(std::int64_t{0});
            t103.push_back(std::move(e105));
            gr::pmt::Value e106;
            e106 = gr::pmt::Value(std::pmr::string("timing"));
            t103.push_back(std::move(e106));
            gr::pmt::Value e107;
            e107 = gr::pmt::Value(std::int64_t{0});
            t103.push_back(std::move(e107));
            e102 = gr::pmt::Value(std::move(t103));
            t53.push_back(std::move(e102));
            m24[std::pmr::string("connections")] = gr::pmt::Value(std::move(t53));
            gr::Tensor<gr::pmt::Value> t108;
            gr::pmt::Value e109;
            gr::Tensor<gr::pmt::Value> t110;
            gr::pmt::Value e111;
            e111 = gr::pmt::Value(std::pmr::string("split"));
            t110.push_back(std::move(e111));
            gr::pmt::Value e112;
            e112 = gr::pmt::Value(std::pmr::string("INPUT"));
            t110.push_back(std::move(e112));
            gr::pmt::Value e113;
            e113 = gr::pmt::Value(std::pmr::string("in"));
            t110.push_back(std::move(e113));
            gr::pmt::Value e114;
            e114 = gr::pmt::Value(std::pmr::string("in"));
            t110.push_back(std::move(e114));
            e109 = gr::pmt::Value(std::move(t110));
            t108.push_back(std::move(e109));
            gr::pmt::Value e115;
            gr::Tensor<gr::pmt::Value> t116;
            gr::pmt::Value e117;
            e117 = gr::pmt::Value(std::pmr::string("timing"));
            t116.push_back(std::move(e117));
            gr::pmt::Value e118;
            e118 = gr::pmt::Value(std::pmr::string("OUTPUT"));
            t116.push_back(std::move(e118));
            gr::pmt::Value e119;
            e119 = gr::pmt::Value(std::pmr::string("out"));
            t116.push_back(std::move(e119));
            gr::pmt::Value e120;
            e120 = gr::pmt::Value(std::pmr::string("out"));
            t116.push_back(std::move(e120));
            e115 = gr::pmt::Value(std::move(t116));
            t108.push_back(std::move(e115));
            m24[std::pmr::string("exported_ports")] = gr::pmt::Value(std::move(t108));
            m2[std::pmr::string("graph")] = gr::pmt::Value(std::move(m24));
            m2[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("SUBGRAPH"));
            gr::property_map m121;
            m121[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("afsk_demod"));
            m2[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m121));
            e1 = gr::pmt::Value(std::move(m2));
            t0.push_back(std::move(e1));
            def.definition[std::pmr::string("blocks")] = gr::pmt::Value(std::move(t0));
            gr::property_map m122;
            m122[std::pmr::string("block_type")] = gr::pmt::Value(std::pmr::string("gr::recipes::AfskDemod"));
            m122[std::pmr::string("plugin_author")] = gr::pmt::Value(std::pmr::string("gnuradio4 recipes"));
            m122[std::pmr::string("plugin_license")] = gr::pmt::Value(std::pmr::string("MIT"));
            m122[std::pmr::string("plugin_name")] = gr::pmt::Value(std::pmr::string("GrRecipes"));
            m122[std::pmr::string("plugin_version")] = gr::pmt::Value(std::pmr::string("2026-09-02"));
            def.definition[std::pmr::string("definition_metadata")] = gr::pmt::Value(std::move(m122));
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
        values[std::pmr::string("mark_hz")] = parameters.mark_hz;
        values[std::pmr::string("space_hz")] = parameters.space_hz;
        values[std::pmr::string("decimation")] = parameters.decimation;
        values[std::pmr::string("hilbert_taps")] = parameters.hilbert_taps;
        values[std::pmr::string("channel_bandwidth")] = parameters.channel_bandwidth;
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

#endif // GNURADIO_RECIPES_AFSKDEMOD_HPP
