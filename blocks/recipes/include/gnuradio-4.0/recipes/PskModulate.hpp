// Generated from blocks/recipes/PskModulate.yaml, the source of truth. Do not edit.
// Regenerate with gr4-recipe-gen. qa_Recipes diffs this file against a fresh emission.
#ifndef GNURADIO_RECIPES_PSKMODULATE_HPP
#define GNURADIO_RECIPES_PSKMODULATE_HPP

#include <memory>
#include <string>
#include <utility>

#include <gnuradio-4.0/Graph.hpp>
#include <gnuradio-4.0/Graph_yaml_importer.hpp>
#include <gnuradio-4.0/PluginLoader.hpp>

namespace gr::recipes {

struct PskModulate {
    struct Parameters {
        std::uint32_t samples_per_symbol = std::uint32_t{4}; // output samples per symbol, at least 2
        float excess_bw = 0.35f; // root-raised-cosine excess bandwidth, from 0 to 1
        std::uint32_t span = std::uint32_t{11}; // pulse length in symbols
        std::uint32_t arity = std::uint32_t{4}; // number of points M, a power of two up to 256
        float phase_offset = 0.7853982f; // angle of the point labeled label_xor, in radians
        std::uint32_t label_xor = std::uint32_t{3}; // value added by exclusive or to each Gray label
        bool differential = false; // code each symbol as a turn of the previous point
    };

    [[nodiscard]] static const gr::detail::YamlDefinitionsLoader::Definition& definition() {
        static const gr::detail::YamlDefinitionsLoader::Definition kDefinition = [] {
            gr::detail::YamlDefinitionsLoader::Definition def;
            def.metadata.block_type = "gr::recipes::PskModulate";
            gr::Tensor<gr::pmt::Value> t0;
            gr::pmt::Value e1;
            gr::property_map m2;
            gr::Tensor<gr::pmt::Value> t3;
            gr::pmt::Value e4;
            gr::property_map m5;
            m5[std::pmr::string("default")] = gr::pmt::Value(std::uint32_t{4});
            m5[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("output samples per symbol, at least 2"));
            m5[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("samples_per_symbol"));
            m5[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("uint32"));
            e4 = gr::pmt::Value(std::move(m5));
            t3.push_back(std::move(e4));
            gr::pmt::Value e6;
            gr::property_map m7;
            m7[std::pmr::string("default")] = gr::pmt::Value(0.35f);
            m7[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("root-raised-cosine excess bandwidth, from 0 to 1"));
            m7[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("excess_bw"));
            m7[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("float32"));
            e6 = gr::pmt::Value(std::move(m7));
            t3.push_back(std::move(e6));
            gr::pmt::Value e8;
            gr::property_map m9;
            m9[std::pmr::string("default")] = gr::pmt::Value(std::uint32_t{11});
            m9[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("pulse length in symbols"));
            m9[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("span"));
            m9[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("uint32"));
            e8 = gr::pmt::Value(std::move(m9));
            t3.push_back(std::move(e8));
            gr::pmt::Value e10;
            gr::property_map m11;
            m11[std::pmr::string("default")] = gr::pmt::Value(std::uint32_t{4});
            m11[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("number of points M, a power of two up to 256"));
            m11[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("arity"));
            m11[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("uint32"));
            e10 = gr::pmt::Value(std::move(m11));
            t3.push_back(std::move(e10));
            gr::pmt::Value e12;
            gr::property_map m13;
            m13[std::pmr::string("default")] = gr::pmt::Value(0.7853982f);
            m13[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("angle of the point labeled label_xor, in radians"));
            m13[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("phase_offset"));
            m13[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("float32"));
            e12 = gr::pmt::Value(std::move(m13));
            t3.push_back(std::move(e12));
            gr::pmt::Value e14;
            gr::property_map m15;
            m15[std::pmr::string("default")] = gr::pmt::Value(std::uint32_t{3});
            m15[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("value added by exclusive or to each Gray label"));
            m15[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("label_xor"));
            m15[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("uint32"));
            e14 = gr::pmt::Value(std::move(m15));
            t3.push_back(std::move(e14));
            gr::pmt::Value e16;
            gr::property_map m17;
            m17[std::pmr::string("default")] = gr::pmt::Value(false);
            m17[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("code each symbol as a turn of the previous point"));
            m17[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("differential"));
            m17[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("bool"));
            e16 = gr::pmt::Value(std::move(m17));
            t3.push_back(std::move(e16));
            m2[std::pmr::string("exported_parameters")] = gr::pmt::Value(std::move(t3));
            gr::property_map m18;
            gr::Tensor<gr::pmt::Value> t19;
            gr::pmt::Value e20;
            gr::property_map m21;
            m21[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::math::RepackBits"));
            gr::property_map m22;
            m22[std::pmr::string("bits_in")] = gr::pmt::Value(std::uint32_t{8});
            m22[std::pmr::string("bits_out")] = gr::pmt::Value(std::pmr::string("=clamp(arity - 1, 0, 1) + clamp(arity - 3, 0, 1) + clamp(arity - 7, 0, 1) + clamp(arity - 15, 0, 1) + clamp(arity - 31, 0, 1) + clamp(arity - 63, 0, 1) + clamp(arity - 127, 0, 1) + clamp(arity - 255, 0, 1)"));
            m22[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("symbols"));
            m21[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m22));
            e20 = gr::pmt::Value(std::move(m21));
            t19.push_back(std::move(e20));
            gr::pmt::Value e23;
            gr::property_map m24;
            m24[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::digital::ConstellationEncoder<float32>"));
            gr::property_map m25;
            m25[std::pmr::string("arity")] = gr::pmt::Value(std::pmr::string("=arity"));
            m25[std::pmr::string("constellation")] = gr::pmt::Value(std::pmr::string("psk"));
            m25[std::pmr::string("differential")] = gr::pmt::Value(std::pmr::string("=differential"));
            m25[std::pmr::string("label_xor")] = gr::pmt::Value(std::pmr::string("=label_xor"));
            m25[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("mapper"));
            m25[std::pmr::string("phase_offset")] = gr::pmt::Value(std::pmr::string("=phase_offset"));
            m24[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m25));
            e23 = gr::pmt::Value(std::move(m24));
            t19.push_back(std::move(e23));
            gr::pmt::Value e26;
            gr::property_map m27;
            m27[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::filter::PulseShaper<complex<float32>>"));
            gr::property_map m28;
            m28[std::pmr::string("excess_bw")] = gr::pmt::Value(std::pmr::string("=excess_bw"));
            m28[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("shaper"));
            m28[std::pmr::string("samples_per_symbol")] = gr::pmt::Value(std::pmr::string("=samples_per_symbol"));
            m28[std::pmr::string("span")] = gr::pmt::Value(std::pmr::string("=span"));
            m27[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m28));
            e26 = gr::pmt::Value(std::move(m27));
            t19.push_back(std::move(e26));
            m18[std::pmr::string("blocks")] = gr::pmt::Value(std::move(t19));
            gr::Tensor<gr::pmt::Value> t29;
            gr::pmt::Value e30;
            gr::Tensor<gr::pmt::Value> t31;
            gr::pmt::Value e32;
            e32 = gr::pmt::Value(std::pmr::string("symbols"));
            t31.push_back(std::move(e32));
            gr::pmt::Value e33;
            e33 = gr::pmt::Value(std::int64_t{0});
            t31.push_back(std::move(e33));
            gr::pmt::Value e34;
            e34 = gr::pmt::Value(std::pmr::string("mapper"));
            t31.push_back(std::move(e34));
            gr::pmt::Value e35;
            e35 = gr::pmt::Value(std::int64_t{0});
            t31.push_back(std::move(e35));
            e30 = gr::pmt::Value(std::move(t31));
            t29.push_back(std::move(e30));
            gr::pmt::Value e36;
            gr::Tensor<gr::pmt::Value> t37;
            gr::pmt::Value e38;
            e38 = gr::pmt::Value(std::pmr::string("mapper"));
            t37.push_back(std::move(e38));
            gr::pmt::Value e39;
            e39 = gr::pmt::Value(std::int64_t{0});
            t37.push_back(std::move(e39));
            gr::pmt::Value e40;
            e40 = gr::pmt::Value(std::pmr::string("shaper"));
            t37.push_back(std::move(e40));
            gr::pmt::Value e41;
            e41 = gr::pmt::Value(std::int64_t{0});
            t37.push_back(std::move(e41));
            e36 = gr::pmt::Value(std::move(t37));
            t29.push_back(std::move(e36));
            m18[std::pmr::string("connections")] = gr::pmt::Value(std::move(t29));
            gr::Tensor<gr::pmt::Value> t42;
            gr::pmt::Value e43;
            gr::Tensor<gr::pmt::Value> t44;
            gr::pmt::Value e45;
            e45 = gr::pmt::Value(std::pmr::string("symbols"));
            t44.push_back(std::move(e45));
            gr::pmt::Value e46;
            e46 = gr::pmt::Value(std::pmr::string("INPUT"));
            t44.push_back(std::move(e46));
            gr::pmt::Value e47;
            e47 = gr::pmt::Value(std::pmr::string("in"));
            t44.push_back(std::move(e47));
            gr::pmt::Value e48;
            e48 = gr::pmt::Value(std::pmr::string("in"));
            t44.push_back(std::move(e48));
            e43 = gr::pmt::Value(std::move(t44));
            t42.push_back(std::move(e43));
            gr::pmt::Value e49;
            gr::Tensor<gr::pmt::Value> t50;
            gr::pmt::Value e51;
            e51 = gr::pmt::Value(std::pmr::string("shaper"));
            t50.push_back(std::move(e51));
            gr::pmt::Value e52;
            e52 = gr::pmt::Value(std::pmr::string("OUTPUT"));
            t50.push_back(std::move(e52));
            gr::pmt::Value e53;
            e53 = gr::pmt::Value(std::pmr::string("out"));
            t50.push_back(std::move(e53));
            gr::pmt::Value e54;
            e54 = gr::pmt::Value(std::pmr::string("out"));
            t50.push_back(std::move(e54));
            e49 = gr::pmt::Value(std::move(t50));
            t42.push_back(std::move(e49));
            m18[std::pmr::string("exported_ports")] = gr::pmt::Value(std::move(t42));
            m2[std::pmr::string("graph")] = gr::pmt::Value(std::move(m18));
            m2[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("SUBGRAPH"));
            gr::property_map m55;
            m55[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("psk_modulate"));
            m2[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m55));
            e1 = gr::pmt::Value(std::move(m2));
            t0.push_back(std::move(e1));
            def.definition[std::pmr::string("blocks")] = gr::pmt::Value(std::move(t0));
            gr::property_map m56;
            m56[std::pmr::string("block_type")] = gr::pmt::Value(std::pmr::string("gr::recipes::PskModulate"));
            m56[std::pmr::string("plugin_author")] = gr::pmt::Value(std::pmr::string("gnuradio4 recipes"));
            m56[std::pmr::string("plugin_license")] = gr::pmt::Value(std::pmr::string("MIT"));
            m56[std::pmr::string("plugin_name")] = gr::pmt::Value(std::pmr::string("GrRecipes"));
            m56[std::pmr::string("plugin_version")] = gr::pmt::Value(std::pmr::string("2026-10-20"));
            def.definition[std::pmr::string("definition_metadata")] = gr::pmt::Value(std::move(m56));
            return def;
        }();
        return kDefinition;
    }

    // Builds the composite through the loader's instantiation path and adds it to `graph`.
    // The bindings attach as they do in the loader, and live parameter changes behave the same.
    // No YAML is parsed and no file is read.
    static std::shared_ptr<gr::BlockModel> emplace(gr::Graph& graph, Parameters parameters) {
        gr::property_map values;
        values[std::pmr::string("samples_per_symbol")] = parameters.samples_per_symbol;
        values[std::pmr::string("excess_bw")] = parameters.excess_bw;
        values[std::pmr::string("span")] = parameters.span;
        values[std::pmr::string("arity")] = parameters.arity;
        values[std::pmr::string("phase_offset")] = parameters.phase_offset;
        values[std::pmr::string("label_xor")] = parameters.label_xor;
        values[std::pmr::string("differential")] = parameters.differential;
        auto composite = gr::detail::instantiateBlockFromYamlDefinition(gr::globalPluginLoader(), definition(), values);
        if (!composite.has_value()) {
            return nullptr;
        }
        return graph.addBlock(*composite);
    }
};

} // namespace gr::recipes

#endif // GNURADIO_RECIPES_PSKMODULATE_HPP
