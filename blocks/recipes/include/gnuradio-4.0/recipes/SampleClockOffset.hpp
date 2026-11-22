// Generated from blocks/recipes/SampleClockOffset.yaml, the source of truth. Do not edit.
// Regenerate with gr4-recipe-gen. qa_Recipes diffs this file against a fresh emission.
#ifndef GNURADIO_RECIPES_SAMPLECLOCKOFFSET_HPP
#define GNURADIO_RECIPES_SAMPLECLOCKOFFSET_HPP

#include <memory>
#include <string>
#include <utility>

#include <gnuradio-4.0/Graph.hpp>
#include <gnuradio-4.0/Graph_yaml_importer.hpp>
#include <gnuradio-4.0/PluginLoader.hpp>

namespace gr::recipes {

struct SampleClockOffset {
    struct Parameters {
        double ppm = 0.0; // clock error in parts per million, positive for a fast clock
        float attenuation_db = 60.0f; // stopband target sizing the resampler's prototype and polyphase bank
    };

    [[nodiscard]] static const gr::detail::YamlDefinitionsLoader::Definition& definition() {
        static const gr::detail::YamlDefinitionsLoader::Definition kDefinition = [] {
            gr::detail::YamlDefinitionsLoader::Definition def;
            def.metadata.block_type = "gr::recipes::SampleClockOffset";
            gr::Tensor<gr::pmt::Value> t0;
            gr::pmt::Value e1;
            gr::property_map m2;
            gr::Tensor<gr::pmt::Value> t3;
            gr::pmt::Value e4;
            gr::property_map m5;
            m5[std::pmr::string("default")] = gr::pmt::Value(0.0);
            m5[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("clock error in parts per million, positive for a fast clock"));
            m5[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("ppm"));
            m5[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("float64"));
            e4 = gr::pmt::Value(std::move(m5));
            t3.push_back(std::move(e4));
            gr::pmt::Value e6;
            gr::property_map m7;
            m7[std::pmr::string("default")] = gr::pmt::Value(60.0f);
            m7[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("stopband target sizing the resampler's prototype and polyphase bank"));
            m7[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("attenuation_db"));
            m7[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("float32"));
            e6 = gr::pmt::Value(std::move(m7));
            t3.push_back(std::move(e6));
            m2[std::pmr::string("exported_parameters")] = gr::pmt::Value(std::move(t3));
            gr::property_map m8;
            gr::Tensor<gr::pmt::Value> t9;
            gr::pmt::Value e10;
            gr::property_map m11;
            m11[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::filter::ArbitraryRateResampler<complex<float32>>"));
            gr::property_map m12;
            m12[std::pmr::string("attenuation_db")] = gr::pmt::Value(std::pmr::string("=attenuation_db"));
            m12[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("clock"));
            m12[std::pmr::string("rate")] = gr::pmt::Value(std::pmr::string("=1 + ppm * 1e-6"));
            m11[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m12));
            e10 = gr::pmt::Value(std::move(m11));
            t9.push_back(std::move(e10));
            m8[std::pmr::string("blocks")] = gr::pmt::Value(std::move(t9));
            gr::Tensor<gr::pmt::Value> t13;
            m8[std::pmr::string("connections")] = gr::pmt::Value(std::move(t13));
            gr::Tensor<gr::pmt::Value> t14;
            gr::pmt::Value e15;
            gr::Tensor<gr::pmt::Value> t16;
            gr::pmt::Value e17;
            e17 = gr::pmt::Value(std::pmr::string("clock"));
            t16.push_back(std::move(e17));
            gr::pmt::Value e18;
            e18 = gr::pmt::Value(std::pmr::string("INPUT"));
            t16.push_back(std::move(e18));
            gr::pmt::Value e19;
            e19 = gr::pmt::Value(std::pmr::string("in"));
            t16.push_back(std::move(e19));
            gr::pmt::Value e20;
            e20 = gr::pmt::Value(std::pmr::string("in"));
            t16.push_back(std::move(e20));
            e15 = gr::pmt::Value(std::move(t16));
            t14.push_back(std::move(e15));
            gr::pmt::Value e21;
            gr::Tensor<gr::pmt::Value> t22;
            gr::pmt::Value e23;
            e23 = gr::pmt::Value(std::pmr::string("clock"));
            t22.push_back(std::move(e23));
            gr::pmt::Value e24;
            e24 = gr::pmt::Value(std::pmr::string("OUTPUT"));
            t22.push_back(std::move(e24));
            gr::pmt::Value e25;
            e25 = gr::pmt::Value(std::pmr::string("out"));
            t22.push_back(std::move(e25));
            gr::pmt::Value e26;
            e26 = gr::pmt::Value(std::pmr::string("out"));
            t22.push_back(std::move(e26));
            e21 = gr::pmt::Value(std::move(t22));
            t14.push_back(std::move(e21));
            m8[std::pmr::string("exported_ports")] = gr::pmt::Value(std::move(t14));
            m2[std::pmr::string("graph")] = gr::pmt::Value(std::move(m8));
            m2[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("SUBGRAPH"));
            gr::property_map m27;
            m27[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("sample_clock_offset"));
            m2[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m27));
            e1 = gr::pmt::Value(std::move(m2));
            t0.push_back(std::move(e1));
            def.definition[std::pmr::string("blocks")] = gr::pmt::Value(std::move(t0));
            gr::property_map m28;
            m28[std::pmr::string("block_type")] = gr::pmt::Value(std::pmr::string("gr::recipes::SampleClockOffset"));
            m28[std::pmr::string("plugin_author")] = gr::pmt::Value(std::pmr::string("gnuradio4 recipes"));
            m28[std::pmr::string("plugin_license")] = gr::pmt::Value(std::pmr::string("MIT"));
            m28[std::pmr::string("plugin_name")] = gr::pmt::Value(std::pmr::string("GrRecipes"));
            m28[std::pmr::string("plugin_version")] = gr::pmt::Value(std::pmr::string("2026-08-31"));
            def.definition[std::pmr::string("definition_metadata")] = gr::pmt::Value(std::move(m28));
            return def;
        }();
        return kDefinition;
    }

    // Builds the composite through the loader's instantiation path and adds it to `graph`.
    // The bindings attach as they do in the loader, and live parameter changes behave the same.
    // No YAML is parsed and no file is read.
    static std::shared_ptr<gr::BlockModel> emplace(gr::Graph& graph, Parameters parameters) {
        gr::property_map values;
        values[std::pmr::string("ppm")] = parameters.ppm;
        values[std::pmr::string("attenuation_db")] = parameters.attenuation_db;
        auto composite = gr::detail::instantiateBlockFromYamlDefinition(gr::globalPluginLoader(), definition(), values);
        if (!composite.has_value()) {
            return nullptr;
        }
        return graph.addBlock(*composite);
    }
};

} // namespace gr::recipes

#endif // GNURADIO_RECIPES_SAMPLECLOCKOFFSET_HPP
