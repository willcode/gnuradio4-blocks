// Generated from blocks/recipes/KissStreamDecode.yaml, the source of truth. Do not edit.
// Regenerate with gr4-recipe-gen. qa_Recipes diffs this file against a fresh emission.
#ifndef GNURADIO_RECIPES_KISSSTREAMDECODE_HPP
#define GNURADIO_RECIPES_KISSSTREAMDECODE_HPP

#include <memory>
#include <string>
#include <utility>

#include <gnuradio-4.0/Graph.hpp>
#include <gnuradio-4.0/Graph_yaml_importer.hpp>
#include <gnuradio-4.0/PluginLoader.hpp>

namespace gr::recipes {

struct KissStreamDecode {
    struct Parameters {
        // Required parameters are constructor arguments. Omitting one is a compile error.
        // The loader enforces the same requirement at run time.
        Parameters(std::uint32_t max_payload_items_) : max_payload_items(std::move(max_payload_items_)) {}
        std::uint32_t drop_head = std::uint32_t{0}; // items removed from the start of each input record
        std::uint32_t max_payload_items; // DelimiterExtractor's bound on a decoded frame's items (required)
        bool read_timestamp = false; // read a command-9 control frame as the next data frame's timestamp
    };

    [[nodiscard]] static const gr::detail::YamlDefinitionsLoader::Definition& definition() {
        static const gr::detail::YamlDefinitionsLoader::Definition kDefinition = [] {
            gr::detail::YamlDefinitionsLoader::Definition def;
            def.metadata.block_type = "gr::recipes::KissStreamDecode";
            gr::Tensor<gr::pmt::Value> t0;
            gr::pmt::Value e1;
            gr::property_map m2;
            gr::Tensor<gr::pmt::Value> t3;
            gr::pmt::Value e4;
            gr::property_map m5;
            m5[std::pmr::string("default")] = gr::pmt::Value(std::uint32_t{0});
            m5[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("items removed from the start of each input record"));
            m5[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("drop_head"));
            m5[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("uint32"));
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
            m13[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::basic::RecordTrim"));
            gr::property_map m14;
            m14[std::pmr::string("drop_head")] = gr::pmt::Value(std::pmr::string("=drop_head"));
            m14[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("trim"));
            m13[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m14));
            e12 = gr::pmt::Value(std::move(m13));
            t11.push_back(std::move(e12));
            gr::pmt::Value e15;
            gr::property_map m16;
            m16[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::basic::DataSetToStream<uint8>"));
            gr::property_map m17;
            m17[std::pmr::string("boundary_label")] = gr::pmt::Value(std::pmr::string(""));
            m17[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("flatten"));
            m16[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m17));
            e15 = gr::pmt::Value(std::move(m16));
            t11.push_back(std::move(e15));
            gr::pmt::Value e18;
            gr::property_map m19;
            m19[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::digital::DelimiterExtractor<uint8>"));
            gr::property_map m20;
            m20[std::pmr::string("bits_per_item")] = gr::pmt::Value(std::uint32_t{8});
            m20[std::pmr::string("end_delimiter")] = gr::pmt::Value(std::pmr::string("11000000"));
            m20[std::pmr::string("escape_item")] = gr::pmt::Value(std::uint32_t{219});
            m20[std::pmr::string("escape_map")] = gr::pmt::Value(gr::Tensor<std::uint32_t>(gr::data_from, {std::uint32_t{220}, std::uint32_t{192}, std::uint32_t{221}, std::uint32_t{219}}));
            m20[std::pmr::string("max_payload_items")] = gr::pmt::Value(std::pmr::string("=max_payload_items"));
            m20[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("extractor"));
            m20[std::pmr::string("transparency")] = gr::pmt::Value(std::pmr::string("byte_escape"));
            m20[std::pmr::string("trigger_resets")] = gr::pmt::Value(false);
            m19[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m20));
            e18 = gr::pmt::Value(std::move(m19));
            t11.push_back(std::move(e18));
            gr::pmt::Value e21;
            gr::property_map m22;
            m22[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::ax25::KissDecode"));
            gr::property_map m23;
            m23[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("kiss"));
            m23[std::pmr::string("read_timestamp")] = gr::pmt::Value(std::pmr::string("=read_timestamp"));
            m22[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m23));
            e21 = gr::pmt::Value(std::move(m22));
            t11.push_back(std::move(e21));
            m10[std::pmr::string("blocks")] = gr::pmt::Value(std::move(t11));
            gr::Tensor<gr::pmt::Value> t24;
            gr::pmt::Value e25;
            gr::Tensor<gr::pmt::Value> t26;
            gr::pmt::Value e27;
            e27 = gr::pmt::Value(std::pmr::string("trim"));
            t26.push_back(std::move(e27));
            gr::pmt::Value e28;
            e28 = gr::pmt::Value(std::int64_t{0});
            t26.push_back(std::move(e28));
            gr::pmt::Value e29;
            e29 = gr::pmt::Value(std::pmr::string("flatten"));
            t26.push_back(std::move(e29));
            gr::pmt::Value e30;
            e30 = gr::pmt::Value(std::int64_t{0});
            t26.push_back(std::move(e30));
            e25 = gr::pmt::Value(std::move(t26));
            t24.push_back(std::move(e25));
            gr::pmt::Value e31;
            gr::Tensor<gr::pmt::Value> t32;
            gr::pmt::Value e33;
            e33 = gr::pmt::Value(std::pmr::string("flatten"));
            t32.push_back(std::move(e33));
            gr::pmt::Value e34;
            e34 = gr::pmt::Value(std::int64_t{0});
            t32.push_back(std::move(e34));
            gr::pmt::Value e35;
            e35 = gr::pmt::Value(std::pmr::string("extractor"));
            t32.push_back(std::move(e35));
            gr::pmt::Value e36;
            e36 = gr::pmt::Value(std::int64_t{0});
            t32.push_back(std::move(e36));
            e31 = gr::pmt::Value(std::move(t32));
            t24.push_back(std::move(e31));
            gr::pmt::Value e37;
            gr::Tensor<gr::pmt::Value> t38;
            gr::pmt::Value e39;
            e39 = gr::pmt::Value(std::pmr::string("extractor"));
            t38.push_back(std::move(e39));
            gr::pmt::Value e40;
            e40 = gr::pmt::Value(std::int64_t{0});
            t38.push_back(std::move(e40));
            gr::pmt::Value e41;
            e41 = gr::pmt::Value(std::pmr::string("kiss"));
            t38.push_back(std::move(e41));
            gr::pmt::Value e42;
            e42 = gr::pmt::Value(std::int64_t{0});
            t38.push_back(std::move(e42));
            e37 = gr::pmt::Value(std::move(t38));
            t24.push_back(std::move(e37));
            m10[std::pmr::string("connections")] = gr::pmt::Value(std::move(t24));
            gr::Tensor<gr::pmt::Value> t43;
            gr::pmt::Value e44;
            gr::Tensor<gr::pmt::Value> t45;
            gr::pmt::Value e46;
            e46 = gr::pmt::Value(std::pmr::string("trim"));
            t45.push_back(std::move(e46));
            gr::pmt::Value e47;
            e47 = gr::pmt::Value(std::pmr::string("INPUT"));
            t45.push_back(std::move(e47));
            gr::pmt::Value e48;
            e48 = gr::pmt::Value(std::pmr::string("in"));
            t45.push_back(std::move(e48));
            gr::pmt::Value e49;
            e49 = gr::pmt::Value(std::pmr::string("in"));
            t45.push_back(std::move(e49));
            e44 = gr::pmt::Value(std::move(t45));
            t43.push_back(std::move(e44));
            gr::pmt::Value e50;
            gr::Tensor<gr::pmt::Value> t51;
            gr::pmt::Value e52;
            e52 = gr::pmt::Value(std::pmr::string("kiss"));
            t51.push_back(std::move(e52));
            gr::pmt::Value e53;
            e53 = gr::pmt::Value(std::pmr::string("OUTPUT"));
            t51.push_back(std::move(e53));
            gr::pmt::Value e54;
            e54 = gr::pmt::Value(std::pmr::string("out"));
            t51.push_back(std::move(e54));
            gr::pmt::Value e55;
            e55 = gr::pmt::Value(std::pmr::string("out"));
            t51.push_back(std::move(e55));
            e50 = gr::pmt::Value(std::move(t51));
            t43.push_back(std::move(e50));
            m10[std::pmr::string("exported_ports")] = gr::pmt::Value(std::move(t43));
            m2[std::pmr::string("graph")] = gr::pmt::Value(std::move(m10));
            m2[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("SUBGRAPH"));
            gr::property_map m56;
            m56[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("kiss_stream_decode"));
            m2[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m56));
            e1 = gr::pmt::Value(std::move(m2));
            t0.push_back(std::move(e1));
            def.definition[std::pmr::string("blocks")] = gr::pmt::Value(std::move(t0));
            gr::property_map m57;
            m57[std::pmr::string("block_type")] = gr::pmt::Value(std::pmr::string("gr::recipes::KissStreamDecode"));
            m57[std::pmr::string("plugin_author")] = gr::pmt::Value(std::pmr::string("gnuradio4 recipes"));
            m57[std::pmr::string("plugin_license")] = gr::pmt::Value(std::pmr::string("MIT"));
            m57[std::pmr::string("plugin_name")] = gr::pmt::Value(std::pmr::string("GrRecipes"));
            m57[std::pmr::string("plugin_version")] = gr::pmt::Value(std::pmr::string("2026-09-02"));
            def.definition[std::pmr::string("definition_metadata")] = gr::pmt::Value(std::move(m57));
            return def;
        }();
        return kDefinition;
    }

    // Builds the composite through the loader's instantiation path and adds it to `graph`.
    // The bindings attach as they do in the loader, and live parameter changes behave the same.
    // No YAML is parsed and no file is read.
    static std::shared_ptr<gr::BlockModel> emplace(gr::Graph& graph, Parameters parameters) {
        gr::property_map values;
        values[std::pmr::string("drop_head")] = parameters.drop_head;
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

#endif // GNURADIO_RECIPES_KISSSTREAMDECODE_HPP
