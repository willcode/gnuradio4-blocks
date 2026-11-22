// Generated from blocks/recipes/KissServe.yaml, the source of truth. Do not edit.
// Regenerate with gr4-recipe-gen. qa_Recipes diffs this file against a fresh emission.
#ifndef GNURADIO_RECIPES_KISSSERVE_HPP
#define GNURADIO_RECIPES_KISSSERVE_HPP

#include <memory>
#include <string>
#include <utility>

#include <gnuradio-4.0/Graph.hpp>
#include <gnuradio-4.0/Graph_yaml_importer.hpp>
#include <gnuradio-4.0/PluginLoader.hpp>

namespace gr::recipes {

struct KissServe {
    struct Parameters {
        // Required parameters are constructor arguments. Omitting one is a compile error.
        // The loader enforces the same requirement at run time.
        Parameters(std::string endpoint_, std::uint32_t queue_bytes_) : endpoint(std::move(endpoint_)), queue_bytes(std::move(queue_bytes_)) {}
        std::string endpoint; // 'host:port' address, such as 127.0.0.1:5555 or [::1]:5555 (required)
        bool bind = true; // listen on the endpoint (true) or connect to it (false)
        std::string overflow = std::string("drop_oldest"); // full-queue policy, 'drop_oldest' or 'backpressure'
        std::uint32_t queue_bytes; // bound of the in-process byte queue (required)
        std::uint32_t kiss_port = std::uint32_t{0}; // terminal node controller port of a frame, 0 to 15
        bool emit_timestamp = false; // publish a command-9 frame before each data frame with a non-zero timestamp
    };

    [[nodiscard]] static const gr::detail::YamlDefinitionsLoader::Definition& definition() {
        static const gr::detail::YamlDefinitionsLoader::Definition kDefinition = [] {
            gr::detail::YamlDefinitionsLoader::Definition def;
            def.metadata.block_type = "gr::recipes::KissServe";
            gr::Tensor<gr::pmt::Value> t0;
            gr::pmt::Value e1;
            gr::property_map m2;
            gr::Tensor<gr::pmt::Value> t3;
            gr::pmt::Value e4;
            gr::property_map m5;
            m5[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("'host:port' address, such as 127.0.0.1:5555 or [::1]:5555 (required)"));
            m5[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("endpoint"));
            m5[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("string"));
            e4 = gr::pmt::Value(std::move(m5));
            t3.push_back(std::move(e4));
            gr::pmt::Value e6;
            gr::property_map m7;
            m7[std::pmr::string("default")] = gr::pmt::Value(true);
            m7[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("listen on the endpoint (true) or connect to it (false)"));
            m7[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("bind"));
            m7[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("bool"));
            e6 = gr::pmt::Value(std::move(m7));
            t3.push_back(std::move(e6));
            gr::pmt::Value e8;
            gr::property_map m9;
            m9[std::pmr::string("default")] = gr::pmt::Value(std::pmr::string("drop_oldest"));
            m9[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("full-queue policy, 'drop_oldest' or 'backpressure'"));
            m9[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("overflow"));
            m9[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("string"));
            e8 = gr::pmt::Value(std::move(m9));
            t3.push_back(std::move(e8));
            gr::pmt::Value e10;
            gr::property_map m11;
            m11[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("bound of the in-process byte queue (required)"));
            m11[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("queue_bytes"));
            m11[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("uint32"));
            e10 = gr::pmt::Value(std::move(m11));
            t3.push_back(std::move(e10));
            gr::pmt::Value e12;
            gr::property_map m13;
            m13[std::pmr::string("default")] = gr::pmt::Value(std::uint32_t{0});
            m13[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("terminal node controller port of a frame, 0 to 15"));
            m13[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("kiss_port"));
            m13[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("uint32"));
            e12 = gr::pmt::Value(std::move(m13));
            t3.push_back(std::move(e12));
            gr::pmt::Value e14;
            gr::property_map m15;
            m15[std::pmr::string("default")] = gr::pmt::Value(false);
            m15[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("publish a command-9 frame before each data frame with a non-zero timestamp"));
            m15[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("emit_timestamp"));
            m15[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("bool"));
            e14 = gr::pmt::Value(std::move(m15));
            t3.push_back(std::move(e14));
            m2[std::pmr::string("exported_parameters")] = gr::pmt::Value(std::move(t3));
            gr::property_map m16;
            gr::Tensor<gr::pmt::Value> t17;
            gr::pmt::Value e18;
            gr::property_map m19;
            m19[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::ax25::KissEncode"));
            gr::property_map m20;
            m20[std::pmr::string("emit_timestamp")] = gr::pmt::Value(std::pmr::string("=emit_timestamp"));
            m20[std::pmr::string("kiss_port")] = gr::pmt::Value(std::pmr::string("=kiss_port"));
            m20[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("kiss"));
            m19[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m20));
            e18 = gr::pmt::Value(std::move(m19));
            t17.push_back(std::move(e18));
            gr::pmt::Value e21;
            gr::property_map m22;
            m22[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::digital::DelimiterFramer"));
            gr::property_map m23;
            m23[std::pmr::string("bits_per_item")] = gr::pmt::Value(std::uint32_t{8});
            m23[std::pmr::string("end_delimiter")] = gr::pmt::Value(std::pmr::string("11000000"));
            m23[std::pmr::string("escape_item")] = gr::pmt::Value(std::uint32_t{219});
            m23[std::pmr::string("escape_map")] = gr::pmt::Value(gr::Tensor<std::uint32_t>(gr::data_from, {std::uint32_t{220}, std::uint32_t{192}, std::uint32_t{221}, std::uint32_t{219}}));
            m23[std::pmr::string("max_payload_items")] = gr::pmt::Value(std::uint32_t{4096});
            m23[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("framer"));
            m23[std::pmr::string("transparency")] = gr::pmt::Value(std::pmr::string("byte_escape"));
            m22[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m23));
            e21 = gr::pmt::Value(std::move(m22));
            t17.push_back(std::move(e21));
            gr::pmt::Value e24;
            gr::property_map m25;
            m25[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::basic::DataSetToStream<uint8>"));
            gr::property_map m26;
            m26[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("flatten"));
            m25[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m26));
            e24 = gr::pmt::Value(std::move(m25));
            t17.push_back(std::move(e24));
            gr::pmt::Value e27;
            gr::property_map m28;
            m28[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::network::TcpByteSink"));
            gr::property_map m29;
            m29[std::pmr::string("bind")] = gr::pmt::Value(std::pmr::string("=bind"));
            m29[std::pmr::string("endpoint")] = gr::pmt::Value(std::pmr::string("=endpoint"));
            m29[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("tcp"));
            m29[std::pmr::string("overflow")] = gr::pmt::Value(std::pmr::string("=overflow"));
            m29[std::pmr::string("queue_bytes")] = gr::pmt::Value(std::pmr::string("=queue_bytes"));
            m28[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m29));
            e27 = gr::pmt::Value(std::move(m28));
            t17.push_back(std::move(e27));
            m16[std::pmr::string("blocks")] = gr::pmt::Value(std::move(t17));
            gr::Tensor<gr::pmt::Value> t30;
            gr::pmt::Value e31;
            gr::Tensor<gr::pmt::Value> t32;
            gr::pmt::Value e33;
            e33 = gr::pmt::Value(std::pmr::string("kiss"));
            t32.push_back(std::move(e33));
            gr::pmt::Value e34;
            e34 = gr::pmt::Value(std::int64_t{0});
            t32.push_back(std::move(e34));
            gr::pmt::Value e35;
            e35 = gr::pmt::Value(std::pmr::string("framer"));
            t32.push_back(std::move(e35));
            gr::pmt::Value e36;
            e36 = gr::pmt::Value(std::int64_t{0});
            t32.push_back(std::move(e36));
            e31 = gr::pmt::Value(std::move(t32));
            t30.push_back(std::move(e31));
            gr::pmt::Value e37;
            gr::Tensor<gr::pmt::Value> t38;
            gr::pmt::Value e39;
            e39 = gr::pmt::Value(std::pmr::string("framer"));
            t38.push_back(std::move(e39));
            gr::pmt::Value e40;
            e40 = gr::pmt::Value(std::int64_t{0});
            t38.push_back(std::move(e40));
            gr::pmt::Value e41;
            e41 = gr::pmt::Value(std::pmr::string("flatten"));
            t38.push_back(std::move(e41));
            gr::pmt::Value e42;
            e42 = gr::pmt::Value(std::int64_t{0});
            t38.push_back(std::move(e42));
            e37 = gr::pmt::Value(std::move(t38));
            t30.push_back(std::move(e37));
            gr::pmt::Value e43;
            gr::Tensor<gr::pmt::Value> t44;
            gr::pmt::Value e45;
            e45 = gr::pmt::Value(std::pmr::string("flatten"));
            t44.push_back(std::move(e45));
            gr::pmt::Value e46;
            e46 = gr::pmt::Value(std::int64_t{0});
            t44.push_back(std::move(e46));
            gr::pmt::Value e47;
            e47 = gr::pmt::Value(std::pmr::string("tcp"));
            t44.push_back(std::move(e47));
            gr::pmt::Value e48;
            e48 = gr::pmt::Value(std::int64_t{0});
            t44.push_back(std::move(e48));
            e43 = gr::pmt::Value(std::move(t44));
            t30.push_back(std::move(e43));
            m16[std::pmr::string("connections")] = gr::pmt::Value(std::move(t30));
            gr::Tensor<gr::pmt::Value> t49;
            gr::pmt::Value e50;
            gr::Tensor<gr::pmt::Value> t51;
            gr::pmt::Value e52;
            e52 = gr::pmt::Value(std::pmr::string("kiss"));
            t51.push_back(std::move(e52));
            gr::pmt::Value e53;
            e53 = gr::pmt::Value(std::pmr::string("INPUT"));
            t51.push_back(std::move(e53));
            gr::pmt::Value e54;
            e54 = gr::pmt::Value(std::pmr::string("in"));
            t51.push_back(std::move(e54));
            gr::pmt::Value e55;
            e55 = gr::pmt::Value(std::pmr::string("in"));
            t51.push_back(std::move(e55));
            e50 = gr::pmt::Value(std::move(t51));
            t49.push_back(std::move(e50));
            m16[std::pmr::string("exported_ports")] = gr::pmt::Value(std::move(t49));
            m2[std::pmr::string("graph")] = gr::pmt::Value(std::move(m16));
            m2[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("SUBGRAPH"));
            gr::property_map m56;
            m56[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("kiss_serve"));
            m2[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m56));
            e1 = gr::pmt::Value(std::move(m2));
            t0.push_back(std::move(e1));
            def.definition[std::pmr::string("blocks")] = gr::pmt::Value(std::move(t0));
            gr::property_map m57;
            m57[std::pmr::string("block_type")] = gr::pmt::Value(std::pmr::string("gr::recipes::KissServe"));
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
        values[std::pmr::string("endpoint")] = std::pmr::string(parameters.endpoint);
        values[std::pmr::string("bind")] = parameters.bind;
        values[std::pmr::string("overflow")] = std::pmr::string(parameters.overflow);
        values[std::pmr::string("queue_bytes")] = parameters.queue_bytes;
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

#endif // GNURADIO_RECIPES_KISSSERVE_HPP
