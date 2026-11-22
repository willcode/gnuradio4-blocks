// Generated from blocks/recipes/KissFileWrite.yaml, the source of truth. Do not edit.
// Regenerate with gr4-recipe-gen. qa_Recipes diffs this file against a fresh emission.
#ifndef GNURADIO_RECIPES_KISSFILEWRITE_HPP
#define GNURADIO_RECIPES_KISSFILEWRITE_HPP

#include <memory>
#include <string>
#include <utility>

#include <gnuradio-4.0/Graph.hpp>
#include <gnuradio-4.0/Graph_yaml_importer.hpp>
#include <gnuradio-4.0/PluginLoader.hpp>

namespace gr::recipes {

struct KissFileWrite {
    struct Parameters {
        // Required parameters are constructor arguments. Omitting one is a compile error.
        // The loader enforces the same requirement at run time.
        Parameters(std::string file_name_) : file_name(std::move(file_name_)) {}
        std::string file_name; // path of the KISS file (required)
        std::string mode = std::string("overwrite"); // file write mode, 'overwrite', 'append' or 'multi'
        std::uint32_t kiss_port = std::uint32_t{0}; // terminal node controller port of a frame, 0 to 15
        bool emit_timestamp = false; // publish a command-9 frame before each data frame with a non-zero timestamp
    };

    [[nodiscard]] static const gr::detail::YamlDefinitionsLoader::Definition& definition() {
        static const gr::detail::YamlDefinitionsLoader::Definition kDefinition = [] {
            gr::detail::YamlDefinitionsLoader::Definition def;
            def.metadata.block_type = "gr::recipes::KissFileWrite";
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
            m7[std::pmr::string("default")] = gr::pmt::Value(std::pmr::string("overwrite"));
            m7[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("file write mode, 'overwrite', 'append' or 'multi'"));
            m7[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("mode"));
            m7[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("string"));
            e6 = gr::pmt::Value(std::move(m7));
            t3.push_back(std::move(e6));
            gr::pmt::Value e8;
            gr::property_map m9;
            m9[std::pmr::string("default")] = gr::pmt::Value(std::uint32_t{0});
            m9[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("terminal node controller port of a frame, 0 to 15"));
            m9[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("kiss_port"));
            m9[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("uint32"));
            e8 = gr::pmt::Value(std::move(m9));
            t3.push_back(std::move(e8));
            gr::pmt::Value e10;
            gr::property_map m11;
            m11[std::pmr::string("default")] = gr::pmt::Value(false);
            m11[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("publish a command-9 frame before each data frame with a non-zero timestamp"));
            m11[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("emit_timestamp"));
            m11[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("bool"));
            e10 = gr::pmt::Value(std::move(m11));
            t3.push_back(std::move(e10));
            m2[std::pmr::string("exported_parameters")] = gr::pmt::Value(std::move(t3));
            gr::property_map m12;
            gr::Tensor<gr::pmt::Value> t13;
            gr::pmt::Value e14;
            gr::property_map m15;
            m15[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::ax25::KissEncode"));
            gr::property_map m16;
            m16[std::pmr::string("emit_timestamp")] = gr::pmt::Value(std::pmr::string("=emit_timestamp"));
            m16[std::pmr::string("kiss_port")] = gr::pmt::Value(std::pmr::string("=kiss_port"));
            m16[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("kiss"));
            m15[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m16));
            e14 = gr::pmt::Value(std::move(m15));
            t13.push_back(std::move(e14));
            gr::pmt::Value e17;
            gr::property_map m18;
            m18[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::digital::DelimiterFramer"));
            gr::property_map m19;
            m19[std::pmr::string("bits_per_item")] = gr::pmt::Value(std::uint32_t{8});
            m19[std::pmr::string("end_delimiter")] = gr::pmt::Value(std::pmr::string("11000000"));
            m19[std::pmr::string("escape_item")] = gr::pmt::Value(std::uint32_t{219});
            m19[std::pmr::string("escape_map")] = gr::pmt::Value(gr::Tensor<std::uint32_t>(gr::data_from, {std::uint32_t{220}, std::uint32_t{192}, std::uint32_t{221}, std::uint32_t{219}}));
            m19[std::pmr::string("max_payload_items")] = gr::pmt::Value(std::uint32_t{4096});
            m19[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("framer"));
            m19[std::pmr::string("transparency")] = gr::pmt::Value(std::pmr::string("byte_escape"));
            m18[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m19));
            e17 = gr::pmt::Value(std::move(m18));
            t13.push_back(std::move(e17));
            gr::pmt::Value e20;
            gr::property_map m21;
            m21[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::basic::DataSetToStream<uint8>"));
            gr::property_map m22;
            m22[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("flatten"));
            m21[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m22));
            e20 = gr::pmt::Value(std::move(m21));
            t13.push_back(std::move(e20));
            gr::pmt::Value e23;
            gr::property_map m24;
            m24[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::fileio::BasicFileSink<uint8>"));
            gr::property_map m25;
            m25[std::pmr::string("file_name")] = gr::pmt::Value(std::pmr::string("=file_name"));
            m25[std::pmr::string("mode")] = gr::pmt::Value(std::pmr::string("=mode"));
            m25[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("file"));
            m24[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m25));
            e23 = gr::pmt::Value(std::move(m24));
            t13.push_back(std::move(e23));
            m12[std::pmr::string("blocks")] = gr::pmt::Value(std::move(t13));
            gr::Tensor<gr::pmt::Value> t26;
            gr::pmt::Value e27;
            gr::Tensor<gr::pmt::Value> t28;
            gr::pmt::Value e29;
            e29 = gr::pmt::Value(std::pmr::string("kiss"));
            t28.push_back(std::move(e29));
            gr::pmt::Value e30;
            e30 = gr::pmt::Value(std::int64_t{0});
            t28.push_back(std::move(e30));
            gr::pmt::Value e31;
            e31 = gr::pmt::Value(std::pmr::string("framer"));
            t28.push_back(std::move(e31));
            gr::pmt::Value e32;
            e32 = gr::pmt::Value(std::int64_t{0});
            t28.push_back(std::move(e32));
            e27 = gr::pmt::Value(std::move(t28));
            t26.push_back(std::move(e27));
            gr::pmt::Value e33;
            gr::Tensor<gr::pmt::Value> t34;
            gr::pmt::Value e35;
            e35 = gr::pmt::Value(std::pmr::string("framer"));
            t34.push_back(std::move(e35));
            gr::pmt::Value e36;
            e36 = gr::pmt::Value(std::int64_t{0});
            t34.push_back(std::move(e36));
            gr::pmt::Value e37;
            e37 = gr::pmt::Value(std::pmr::string("flatten"));
            t34.push_back(std::move(e37));
            gr::pmt::Value e38;
            e38 = gr::pmt::Value(std::int64_t{0});
            t34.push_back(std::move(e38));
            e33 = gr::pmt::Value(std::move(t34));
            t26.push_back(std::move(e33));
            gr::pmt::Value e39;
            gr::Tensor<gr::pmt::Value> t40;
            gr::pmt::Value e41;
            e41 = gr::pmt::Value(std::pmr::string("flatten"));
            t40.push_back(std::move(e41));
            gr::pmt::Value e42;
            e42 = gr::pmt::Value(std::int64_t{0});
            t40.push_back(std::move(e42));
            gr::pmt::Value e43;
            e43 = gr::pmt::Value(std::pmr::string("file"));
            t40.push_back(std::move(e43));
            gr::pmt::Value e44;
            e44 = gr::pmt::Value(std::int64_t{0});
            t40.push_back(std::move(e44));
            e39 = gr::pmt::Value(std::move(t40));
            t26.push_back(std::move(e39));
            m12[std::pmr::string("connections")] = gr::pmt::Value(std::move(t26));
            gr::Tensor<gr::pmt::Value> t45;
            gr::pmt::Value e46;
            gr::Tensor<gr::pmt::Value> t47;
            gr::pmt::Value e48;
            e48 = gr::pmt::Value(std::pmr::string("kiss"));
            t47.push_back(std::move(e48));
            gr::pmt::Value e49;
            e49 = gr::pmt::Value(std::pmr::string("INPUT"));
            t47.push_back(std::move(e49));
            gr::pmt::Value e50;
            e50 = gr::pmt::Value(std::pmr::string("in"));
            t47.push_back(std::move(e50));
            gr::pmt::Value e51;
            e51 = gr::pmt::Value(std::pmr::string("in"));
            t47.push_back(std::move(e51));
            e46 = gr::pmt::Value(std::move(t47));
            t45.push_back(std::move(e46));
            m12[std::pmr::string("exported_ports")] = gr::pmt::Value(std::move(t45));
            m2[std::pmr::string("graph")] = gr::pmt::Value(std::move(m12));
            m2[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("SUBGRAPH"));
            gr::property_map m52;
            m52[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("kiss_file_write"));
            m2[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m52));
            e1 = gr::pmt::Value(std::move(m2));
            t0.push_back(std::move(e1));
            def.definition[std::pmr::string("blocks")] = gr::pmt::Value(std::move(t0));
            gr::property_map m53;
            m53[std::pmr::string("block_type")] = gr::pmt::Value(std::pmr::string("gr::recipes::KissFileWrite"));
            m53[std::pmr::string("plugin_author")] = gr::pmt::Value(std::pmr::string("gnuradio4 recipes"));
            m53[std::pmr::string("plugin_license")] = gr::pmt::Value(std::pmr::string("MIT"));
            m53[std::pmr::string("plugin_name")] = gr::pmt::Value(std::pmr::string("GrRecipes"));
            m53[std::pmr::string("plugin_version")] = gr::pmt::Value(std::pmr::string("2026-09-02"));
            def.definition[std::pmr::string("definition_metadata")] = gr::pmt::Value(std::move(m53));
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
        values[std::pmr::string("mode")] = std::pmr::string(parameters.mode);
        values[std::pmr::string("kiss_port")] = parameters.kiss_port;
        values[std::pmr::string("emit_timestamp")] = parameters.emit_timestamp;
        auto composite = gr::detail::instantiateBlockFromYamlDefinition(gr::globalPluginLoader(), definition(), values);
        if (!composite.has_value()) {
            return nullptr;
        }
        return graph.addBlock(*composite);
    }
};

} // namespace gr::recipes

#endif // GNURADIO_RECIPES_KISSFILEWRITE_HPP
