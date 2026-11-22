// Generated from blocks/recipes/KissFileRead.yaml, the source of truth. Do not edit.
// Regenerate with gr4-recipe-gen. qa_Recipes diffs this file against a fresh emission.
#ifndef GNURADIO_RECIPES_KISSFILEREAD_HPP
#define GNURADIO_RECIPES_KISSFILEREAD_HPP

#include <memory>
#include <string>
#include <utility>

#include <gnuradio-4.0/Graph.hpp>
#include <gnuradio-4.0/Graph_yaml_importer.hpp>
#include <gnuradio-4.0/PluginLoader.hpp>

namespace gr::recipes {

struct KissFileRead {
    struct Parameters {
        // Required parameters are constructor arguments. Omitting one is a compile error.
        // The loader enforces the same requirement at run time.
        Parameters(std::string file_name_, std::uint32_t max_payload_items_) : file_name(std::move(file_name_)), max_payload_items(std::move(max_payload_items_)) {}
        std::string file_name; // path of the KISS file (required)
        std::uint32_t max_payload_items; // DelimiterExtractor's bound on a decoded frame's items (required)
        bool read_timestamp = false; // read a command-9 control frame as the next data frame's timestamp
    };

    [[nodiscard]] static const gr::detail::YamlDefinitionsLoader::Definition& definition() {
        static const gr::detail::YamlDefinitionsLoader::Definition kDefinition = [] {
            gr::detail::YamlDefinitionsLoader::Definition def;
            def.metadata.block_type = "gr::recipes::KissFileRead";
            gr::Tensor<gr::pmt::Value> t0;
            gr::pmt::Value e1;
            gr::property_map m2;
            gr::Tensor<gr::pmt::Value> t3;
            gr::pmt::Value e4;
            gr::property_map m5;
            m5[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("path of the KISS file (required)"));
            m5[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("file_name"));
            m5[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("string"));
            e4 = gr::pmt::Value(std::move(m5));
            t3.push_back(std::move(e4));
            gr::pmt::Value e6;
            gr::property_map m7;
            m7[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("DelimiterExtractor's bound on a decoded frame's items (required)"));
            m7[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("max_payload_items"));
            m7[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("uint32"));
            e6 = gr::pmt::Value(std::move(m7));
            t3.push_back(std::move(e6));
            gr::pmt::Value e8;
            gr::property_map m9;
            m9[std::pmr::string("default")] = gr::pmt::Value(false);
            m9[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("read a command-9 control frame as the next data frame's timestamp"));
            m9[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("read_timestamp"));
            m9[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("bool"));
            e8 = gr::pmt::Value(std::move(m9));
            t3.push_back(std::move(e8));
            m2[std::pmr::string("exported_parameters")] = gr::pmt::Value(std::move(t3));
            gr::property_map m10;
            gr::Tensor<gr::pmt::Value> t11;
            gr::pmt::Value e12;
            gr::property_map m13;
            m13[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::fileio::BasicFileSource<uint8>"));
            gr::property_map m14;
            m14[std::pmr::string("file_name")] = gr::pmt::Value(std::pmr::string("=file_name"));
            m14[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("file"));
            m13[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m14));
            e12 = gr::pmt::Value(std::move(m13));
            t11.push_back(std::move(e12));
            gr::pmt::Value e15;
            gr::property_map m16;
            m16[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::digital::DelimiterExtractor<uint8>"));
            gr::property_map m17;
            m17[std::pmr::string("bits_per_item")] = gr::pmt::Value(std::uint32_t{8});
            m17[std::pmr::string("end_delimiter")] = gr::pmt::Value(std::pmr::string("11000000"));
            m17[std::pmr::string("escape_item")] = gr::pmt::Value(std::uint32_t{219});
            m17[std::pmr::string("escape_map")] = gr::pmt::Value(gr::Tensor<std::uint32_t>(gr::data_from, {std::uint32_t{220}, std::uint32_t{192}, std::uint32_t{221}, std::uint32_t{219}}));
            m17[std::pmr::string("max_payload_items")] = gr::pmt::Value(std::pmr::string("=max_payload_items"));
            m17[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("extractor"));
            m17[std::pmr::string("transparency")] = gr::pmt::Value(std::pmr::string("byte_escape"));
            m16[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m17));
            e15 = gr::pmt::Value(std::move(m16));
            t11.push_back(std::move(e15));
            gr::pmt::Value e18;
            gr::property_map m19;
            m19[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::ax25::KissDecode"));
            gr::property_map m20;
            m20[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("kiss"));
            m20[std::pmr::string("read_timestamp")] = gr::pmt::Value(std::pmr::string("=read_timestamp"));
            m19[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m20));
            e18 = gr::pmt::Value(std::move(m19));
            t11.push_back(std::move(e18));
            m10[std::pmr::string("blocks")] = gr::pmt::Value(std::move(t11));
            gr::Tensor<gr::pmt::Value> t21;
            gr::pmt::Value e22;
            gr::Tensor<gr::pmt::Value> t23;
            gr::pmt::Value e24;
            e24 = gr::pmt::Value(std::pmr::string("file"));
            t23.push_back(std::move(e24));
            gr::pmt::Value e25;
            e25 = gr::pmt::Value(std::int64_t{0});
            t23.push_back(std::move(e25));
            gr::pmt::Value e26;
            e26 = gr::pmt::Value(std::pmr::string("extractor"));
            t23.push_back(std::move(e26));
            gr::pmt::Value e27;
            e27 = gr::pmt::Value(std::int64_t{0});
            t23.push_back(std::move(e27));
            e22 = gr::pmt::Value(std::move(t23));
            t21.push_back(std::move(e22));
            gr::pmt::Value e28;
            gr::Tensor<gr::pmt::Value> t29;
            gr::pmt::Value e30;
            e30 = gr::pmt::Value(std::pmr::string("extractor"));
            t29.push_back(std::move(e30));
            gr::pmt::Value e31;
            e31 = gr::pmt::Value(std::int64_t{0});
            t29.push_back(std::move(e31));
            gr::pmt::Value e32;
            e32 = gr::pmt::Value(std::pmr::string("kiss"));
            t29.push_back(std::move(e32));
            gr::pmt::Value e33;
            e33 = gr::pmt::Value(std::int64_t{0});
            t29.push_back(std::move(e33));
            e28 = gr::pmt::Value(std::move(t29));
            t21.push_back(std::move(e28));
            m10[std::pmr::string("connections")] = gr::pmt::Value(std::move(t21));
            gr::Tensor<gr::pmt::Value> t34;
            gr::pmt::Value e35;
            gr::Tensor<gr::pmt::Value> t36;
            gr::pmt::Value e37;
            e37 = gr::pmt::Value(std::pmr::string("kiss"));
            t36.push_back(std::move(e37));
            gr::pmt::Value e38;
            e38 = gr::pmt::Value(std::pmr::string("OUTPUT"));
            t36.push_back(std::move(e38));
            gr::pmt::Value e39;
            e39 = gr::pmt::Value(std::pmr::string("out"));
            t36.push_back(std::move(e39));
            gr::pmt::Value e40;
            e40 = gr::pmt::Value(std::pmr::string("out"));
            t36.push_back(std::move(e40));
            e35 = gr::pmt::Value(std::move(t36));
            t34.push_back(std::move(e35));
            m10[std::pmr::string("exported_ports")] = gr::pmt::Value(std::move(t34));
            m2[std::pmr::string("graph")] = gr::pmt::Value(std::move(m10));
            m2[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("SUBGRAPH"));
            gr::property_map m41;
            m41[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("kiss_file_read"));
            m2[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m41));
            e1 = gr::pmt::Value(std::move(m2));
            t0.push_back(std::move(e1));
            def.definition[std::pmr::string("blocks")] = gr::pmt::Value(std::move(t0));
            gr::property_map m42;
            m42[std::pmr::string("block_type")] = gr::pmt::Value(std::pmr::string("gr::recipes::KissFileRead"));
            m42[std::pmr::string("plugin_author")] = gr::pmt::Value(std::pmr::string("gnuradio4 recipes"));
            m42[std::pmr::string("plugin_license")] = gr::pmt::Value(std::pmr::string("MIT"));
            m42[std::pmr::string("plugin_name")] = gr::pmt::Value(std::pmr::string("GrRecipes"));
            m42[std::pmr::string("plugin_version")] = gr::pmt::Value(std::pmr::string("2026-09-02"));
            def.definition[std::pmr::string("definition_metadata")] = gr::pmt::Value(std::move(m42));
            return def;
        }();
        return kDefinition;
    }

    // Builds the composite through the loader's instantiation path and adds it to `graph`.
    // The bindings attach as they do in the loader, and live parameter changes behave the same.
    // No YAML is parsed and no file is read.
    static std::shared_ptr<gr::BlockModel> emplace(gr::Graph& graph, Parameters parameters) {
        gr::property_map values;
        values[std::pmr::string("file_name")] = std::pmr::string(parameters.file_name);
        values[std::pmr::string("max_payload_items")] = parameters.max_payload_items;
        values[std::pmr::string("read_timestamp")] = parameters.read_timestamp;
        auto composite = gr::detail::instantiateBlockFromYamlDefinition(gr::globalPluginLoader(), definition(), values);
        if (!composite.has_value()) {
            return nullptr;
        }
        return graph.addBlock(*composite);
    }
};

} // namespace gr::recipes

#endif // GNURADIO_RECIPES_KISSFILEREAD_HPP
