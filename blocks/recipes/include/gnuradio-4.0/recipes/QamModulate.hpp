// Generated from blocks/recipes/QamModulate.yaml, the source of truth. Do not edit.
// Regenerate with gr4-recipe-gen. qa_Recipes diffs this file against a fresh emission.
#ifndef GNURADIO_RECIPES_QAMMODULATE_HPP
#define GNURADIO_RECIPES_QAMMODULATE_HPP

#include <memory>
#include <string>
#include <utility>

#include <gnuradio-4.0/Graph.hpp>
#include <gnuradio-4.0/Graph_yaml_importer.hpp>
#include <gnuradio-4.0/PluginLoader.hpp>

namespace gr::recipes {

struct QamModulate {
    struct Parameters {
        std::uint32_t samples_per_symbol = std::uint32_t{4}; // output samples per symbol, at least 2
        float excess_bw = 0.35f; // root-raised-cosine excess bandwidth, from 0 to 1
        std::uint32_t span = std::uint32_t{11}; // pulse length in symbols
        std::uint32_t arity = std::uint32_t{16}; // number of points M: 4, 16, 64 or 256
        bool differential = false; // code each symbol as a quarter turn of the previous point
    };

    [[nodiscard]] static const gr::detail::YamlDefinitionsLoader::Definition& definition() {
        static const gr::detail::YamlDefinitionsLoader::Definition kDefinition = [] {
            gr::detail::YamlDefinitionsLoader::Definition def;
            def.metadata.block_type = "gr::recipes::QamModulate";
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
            m11[std::pmr::string("default")] = gr::pmt::Value(std::uint32_t{16});
            m11[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("number of points M: 4, 16, 64 or 256"));
            m11[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("arity"));
            m11[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("uint32"));
            e10 = gr::pmt::Value(std::move(m11));
            t3.push_back(std::move(e10));
            gr::pmt::Value e12;
            gr::property_map m13;
            m13[std::pmr::string("default")] = gr::pmt::Value(false);
            m13[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("code each symbol as a quarter turn of the previous point"));
            m13[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("differential"));
            m13[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("bool"));
            e12 = gr::pmt::Value(std::move(m13));
            t3.push_back(std::move(e12));
            m2[std::pmr::string("exported_parameters")] = gr::pmt::Value(std::move(t3));
            gr::property_map m14;
            gr::Tensor<gr::pmt::Value> t15;
            gr::pmt::Value e16;
            gr::property_map m17;
            m17[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::math::RepackBits"));
            gr::property_map m18;
            m18[std::pmr::string("bits_in")] = gr::pmt::Value(std::uint32_t{8});
            m18[std::pmr::string("bits_out")] = gr::pmt::Value(std::pmr::string("=clamp(arity - 1, 0, 1) + clamp(arity - 3, 0, 1) + clamp(arity - 7, 0, 1) + clamp(arity - 15, 0, 1) + clamp(arity - 31, 0, 1) + clamp(arity - 63, 0, 1) + clamp(arity - 127, 0, 1) + clamp(arity - 255, 0, 1)"));
            m18[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("symbols"));
            m17[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m18));
            e16 = gr::pmt::Value(std::move(m17));
            t15.push_back(std::move(e16));
            gr::pmt::Value e19;
            gr::property_map m20;
            m20[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::digital::ConstellationEncoder<float32>"));
            gr::property_map m21;
            m21[std::pmr::string("arity")] = gr::pmt::Value(std::pmr::string("=arity"));
            m21[std::pmr::string("constellation")] = gr::pmt::Value(std::pmr::string("qam"));
            m21[std::pmr::string("differential")] = gr::pmt::Value(std::pmr::string("=differential"));
            m21[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("mapper"));
            m20[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m21));
            e19 = gr::pmt::Value(std::move(m20));
            t15.push_back(std::move(e19));
            gr::pmt::Value e22;
            gr::property_map m23;
            m23[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::filter::PulseShaper<complex<float32>>"));
            gr::property_map m24;
            m24[std::pmr::string("excess_bw")] = gr::pmt::Value(std::pmr::string("=excess_bw"));
            m24[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("shaper"));
            m24[std::pmr::string("samples_per_symbol")] = gr::pmt::Value(std::pmr::string("=samples_per_symbol"));
            m24[std::pmr::string("span")] = gr::pmt::Value(std::pmr::string("=span"));
            m23[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m24));
            e22 = gr::pmt::Value(std::move(m23));
            t15.push_back(std::move(e22));
            m14[std::pmr::string("blocks")] = gr::pmt::Value(std::move(t15));
            gr::Tensor<gr::pmt::Value> t25;
            gr::pmt::Value e26;
            gr::Tensor<gr::pmt::Value> t27;
            gr::pmt::Value e28;
            e28 = gr::pmt::Value(std::pmr::string("symbols"));
            t27.push_back(std::move(e28));
            gr::pmt::Value e29;
            e29 = gr::pmt::Value(std::int64_t{0});
            t27.push_back(std::move(e29));
            gr::pmt::Value e30;
            e30 = gr::pmt::Value(std::pmr::string("mapper"));
            t27.push_back(std::move(e30));
            gr::pmt::Value e31;
            e31 = gr::pmt::Value(std::int64_t{0});
            t27.push_back(std::move(e31));
            e26 = gr::pmt::Value(std::move(t27));
            t25.push_back(std::move(e26));
            gr::pmt::Value e32;
            gr::Tensor<gr::pmt::Value> t33;
            gr::pmt::Value e34;
            e34 = gr::pmt::Value(std::pmr::string("mapper"));
            t33.push_back(std::move(e34));
            gr::pmt::Value e35;
            e35 = gr::pmt::Value(std::int64_t{0});
            t33.push_back(std::move(e35));
            gr::pmt::Value e36;
            e36 = gr::pmt::Value(std::pmr::string("shaper"));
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
            e41 = gr::pmt::Value(std::pmr::string("symbols"));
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
            e47 = gr::pmt::Value(std::pmr::string("shaper"));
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
            m51[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("qam_modulate"));
            m2[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m51));
            e1 = gr::pmt::Value(std::move(m2));
            t0.push_back(std::move(e1));
            def.definition[std::pmr::string("blocks")] = gr::pmt::Value(std::move(t0));
            gr::property_map m52;
            m52[std::pmr::string("block_type")] = gr::pmt::Value(std::pmr::string("gr::recipes::QamModulate"));
            m52[std::pmr::string("plugin_author")] = gr::pmt::Value(std::pmr::string("gnuradio4 recipes"));
            m52[std::pmr::string("plugin_license")] = gr::pmt::Value(std::pmr::string("MIT"));
            m52[std::pmr::string("plugin_name")] = gr::pmt::Value(std::pmr::string("GrRecipes"));
            m52[std::pmr::string("plugin_version")] = gr::pmt::Value(std::pmr::string("2026-10-20"));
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
        values[std::pmr::string("samples_per_symbol")] = parameters.samples_per_symbol;
        values[std::pmr::string("excess_bw")] = parameters.excess_bw;
        values[std::pmr::string("span")] = parameters.span;
        values[std::pmr::string("arity")] = parameters.arity;
        values[std::pmr::string("differential")] = parameters.differential;
        auto composite = gr::detail::instantiateBlockFromYamlDefinition(gr::globalPluginLoader(), definition(), values);
        if (!composite.has_value()) {
            return nullptr;
        }
        return graph.addBlock(*composite);
    }
};

} // namespace gr::recipes

#endif // GNURADIO_RECIPES_QAMMODULATE_HPP
