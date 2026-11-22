// Generated from blocks/recipes/HdlcDeframe.yaml, the source of truth. Do not edit.
// Regenerate with gr4-recipe-gen. qa_Recipes diffs this file against a fresh emission.
#ifndef GNURADIO_RECIPES_HDLCDEFRAME_HPP
#define GNURADIO_RECIPES_HDLCDEFRAME_HPP

#include <memory>
#include <string>
#include <utility>

#include <gnuradio-4.0/Graph.hpp>
#include <gnuradio-4.0/Graph_yaml_importer.hpp>
#include <gnuradio-4.0/PluginLoader.hpp>

namespace gr::recipes {

struct HdlcDeframe {
    struct Parameters {
        // Required parameters are constructor arguments. Omitting one is a compile error.
        // The loader enforces the same requirement at run time.
        Parameters(std::uint32_t max_payload_items_) : max_payload_items(std::move(max_payload_items_)) {}
        std::uint32_t max_payload_items; // largest payload a frame may carry, in octets (required)
        std::string coding = std::string("nrzi"); // line code ahead of the framing, 'nrzi' or 'differential'
        std::string payload_bit_order = std::string("lsb_first"); // order the pack stage assembles a de-stuffed octet in
    };

    [[nodiscard]] static const gr::detail::YamlDefinitionsLoader::Definition& definition() {
        static const gr::detail::YamlDefinitionsLoader::Definition kDefinition = [] {
            gr::detail::YamlDefinitionsLoader::Definition def;
            def.metadata.block_type = "gr::recipes::HdlcDeframe";
            gr::Tensor<gr::pmt::Value> t0;
            gr::pmt::Value e1;
            gr::property_map m2;
            gr::Tensor<gr::pmt::Value> t3;
            gr::pmt::Value e4;
            gr::property_map m5;
            m5[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("largest payload a frame may carry, in octets (required)"));
            m5[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("max_payload_items"));
            m5[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("uint32"));
            e4 = gr::pmt::Value(std::move(m5));
            t3.push_back(std::move(e4));
            gr::pmt::Value e6;
            gr::property_map m7;
            m7[std::pmr::string("default")] = gr::pmt::Value(std::pmr::string("nrzi"));
            m7[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("line code ahead of the framing, 'nrzi' or 'differential'"));
            m7[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("coding"));
            m7[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("string"));
            e6 = gr::pmt::Value(std::move(m7));
            t3.push_back(std::move(e6));
            gr::pmt::Value e8;
            gr::property_map m9;
            m9[std::pmr::string("default")] = gr::pmt::Value(std::pmr::string("lsb_first"));
            m9[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("order the pack stage assembles a de-stuffed octet in"));
            m9[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("payload_bit_order"));
            m9[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("string"));
            e8 = gr::pmt::Value(std::move(m9));
            t3.push_back(std::move(e8));
            m2[std::pmr::string("exported_parameters")] = gr::pmt::Value(std::move(t3));
            gr::property_map m10;
            gr::Tensor<gr::pmt::Value> t11;
            gr::pmt::Value e12;
            gr::property_map m13;
            m13[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::digital::DifferentialDecoder<uint8>"));
            gr::property_map m14;
            m14[std::pmr::string("coding")] = gr::pmt::Value(std::pmr::string("=coding"));
            m14[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("line_code"));
            m13[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m14));
            e12 = gr::pmt::Value(std::move(m13));
            t11.push_back(std::move(e12));
            gr::pmt::Value e15;
            gr::property_map m16;
            m16[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::digital::DelimiterExtractor<uint8>"));
            gr::property_map m17;
            m17[std::pmr::string("abort_ones")] = gr::pmt::Value(std::uint32_t{7});
            m17[std::pmr::string("bits_per_item")] = gr::pmt::Value(std::uint32_t{1});
            m17[std::pmr::string("end_delimiter")] = gr::pmt::Value(std::pmr::string("01111110"));
            m17[std::pmr::string("frame_label")] = gr::pmt::Value(std::pmr::string("hdlc"));
            m17[std::pmr::string("max_payload_items")] = gr::pmt::Value(std::pmr::string("=max_payload_items * 8"));
            m17[std::pmr::string("min_payload_items")] = gr::pmt::Value(std::uint32_t{24});
            m17[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("extractor"));
            m17[std::pmr::string("payload_bit_order")] = gr::pmt::Value(std::pmr::string("=payload_bit_order"));
            m17[std::pmr::string("payload_pack_bits")] = gr::pmt::Value(std::uint32_t{8});
            m17[std::pmr::string("stuff_after_ones")] = gr::pmt::Value(std::uint32_t{5});
            m17[std::pmr::string("transparency")] = gr::pmt::Value(std::pmr::string("bit_stuffing"));
            m16[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m17));
            e15 = gr::pmt::Value(std::move(m16));
            t11.push_back(std::move(e15));
            gr::pmt::Value e18;
            gr::property_map m19;
            m19[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::digital::CrcCheck"));
            gr::property_map m20;
            m20[std::pmr::string("crc_byte_order")] = gr::pmt::Value(std::pmr::string("little"));
            m20[std::pmr::string("discard_crc")] = gr::pmt::Value(true);
            m20[std::pmr::string("final_xor")] = gr::pmt::Value(std::uint64_t{65535});
            m20[std::pmr::string("initial_value")] = gr::pmt::Value(std::uint64_t{65535});
            m20[std::pmr::string("input_reflected")] = gr::pmt::Value(true);
            m20[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("check"));
            m20[std::pmr::string("poly")] = gr::pmt::Value(std::uint64_t{4129});
            m20[std::pmr::string("result_reflected")] = gr::pmt::Value(true);
            m20[std::pmr::string("width")] = gr::pmt::Value(std::uint32_t{16});
            m19[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m20));
            e18 = gr::pmt::Value(std::move(m19));
            t11.push_back(std::move(e18));
            m10[std::pmr::string("blocks")] = gr::pmt::Value(std::move(t11));
            gr::Tensor<gr::pmt::Value> t21;
            gr::pmt::Value e22;
            gr::Tensor<gr::pmt::Value> t23;
            gr::pmt::Value e24;
            e24 = gr::pmt::Value(std::pmr::string("line_code"));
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
            e32 = gr::pmt::Value(std::pmr::string("check"));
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
            e37 = gr::pmt::Value(std::pmr::string("line_code"));
            t36.push_back(std::move(e37));
            gr::pmt::Value e38;
            e38 = gr::pmt::Value(std::pmr::string("INPUT"));
            t36.push_back(std::move(e38));
            gr::pmt::Value e39;
            e39 = gr::pmt::Value(std::pmr::string("in"));
            t36.push_back(std::move(e39));
            gr::pmt::Value e40;
            e40 = gr::pmt::Value(std::pmr::string("in"));
            t36.push_back(std::move(e40));
            e35 = gr::pmt::Value(std::move(t36));
            t34.push_back(std::move(e35));
            gr::pmt::Value e41;
            gr::Tensor<gr::pmt::Value> t42;
            gr::pmt::Value e43;
            e43 = gr::pmt::Value(std::pmr::string("check"));
            t42.push_back(std::move(e43));
            gr::pmt::Value e44;
            e44 = gr::pmt::Value(std::pmr::string("OUTPUT"));
            t42.push_back(std::move(e44));
            gr::pmt::Value e45;
            e45 = gr::pmt::Value(std::pmr::string("ok"));
            t42.push_back(std::move(e45));
            gr::pmt::Value e46;
            e46 = gr::pmt::Value(std::pmr::string("out"));
            t42.push_back(std::move(e46));
            e41 = gr::pmt::Value(std::move(t42));
            t34.push_back(std::move(e41));
            gr::pmt::Value e47;
            gr::Tensor<gr::pmt::Value> t48;
            gr::pmt::Value e49;
            e49 = gr::pmt::Value(std::pmr::string("check"));
            t48.push_back(std::move(e49));
            gr::pmt::Value e50;
            e50 = gr::pmt::Value(std::pmr::string("OUTPUT"));
            t48.push_back(std::move(e50));
            gr::pmt::Value e51;
            e51 = gr::pmt::Value(std::pmr::string("fail"));
            t48.push_back(std::move(e51));
            gr::pmt::Value e52;
            e52 = gr::pmt::Value(std::pmr::string("fail"));
            t48.push_back(std::move(e52));
            e47 = gr::pmt::Value(std::move(t48));
            t34.push_back(std::move(e47));
            gr::pmt::Value e53;
            gr::Tensor<gr::pmt::Value> t54;
            gr::pmt::Value e55;
            e55 = gr::pmt::Value(std::pmr::string("extractor"));
            t54.push_back(std::move(e55));
            gr::pmt::Value e56;
            e56 = gr::pmt::Value(std::pmr::string("OUTPUT"));
            t54.push_back(std::move(e56));
            gr::pmt::Value e57;
            e57 = gr::pmt::Value(std::pmr::string("reject"));
            t54.push_back(std::move(e57));
            gr::pmt::Value e58;
            e58 = gr::pmt::Value(std::pmr::string("reject"));
            t54.push_back(std::move(e58));
            e53 = gr::pmt::Value(std::move(t54));
            t34.push_back(std::move(e53));
            m10[std::pmr::string("exported_ports")] = gr::pmt::Value(std::move(t34));
            m2[std::pmr::string("graph")] = gr::pmt::Value(std::move(m10));
            m2[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("SUBGRAPH"));
            gr::property_map m59;
            m59[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("hdlc_deframe"));
            m2[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m59));
            e1 = gr::pmt::Value(std::move(m2));
            t0.push_back(std::move(e1));
            def.definition[std::pmr::string("blocks")] = gr::pmt::Value(std::move(t0));
            gr::property_map m60;
            m60[std::pmr::string("block_type")] = gr::pmt::Value(std::pmr::string("gr::recipes::HdlcDeframe"));
            m60[std::pmr::string("plugin_author")] = gr::pmt::Value(std::pmr::string("gnuradio4 recipes"));
            m60[std::pmr::string("plugin_license")] = gr::pmt::Value(std::pmr::string("MIT"));
            m60[std::pmr::string("plugin_name")] = gr::pmt::Value(std::pmr::string("GrRecipes"));
            m60[std::pmr::string("plugin_version")] = gr::pmt::Value(std::pmr::string("2026-09-02"));
            def.definition[std::pmr::string("definition_metadata")] = gr::pmt::Value(std::move(m60));
            return def;
        }();
        return kDefinition;
    }

    // Builds the composite through the loader's instantiation path and adds it to `graph`.
    // The bindings attach as they do in the loader, and live parameter changes behave the same.
    // No YAML is parsed and no file is read.
    static std::shared_ptr<gr::BlockModel> emplace(gr::Graph& graph, Parameters parameters) {
        gr::property_map values;
        values[std::pmr::string("max_payload_items")] = parameters.max_payload_items;
        values[std::pmr::string("coding")] = std::pmr::string(parameters.coding);
        values[std::pmr::string("payload_bit_order")] = std::pmr::string(parameters.payload_bit_order);
        auto composite = gr::detail::instantiateBlockFromYamlDefinition(gr::globalPluginLoader(), definition(), values);
        if (!composite.has_value()) {
            return nullptr;
        }
        return graph.addBlock(*composite);
    }
};

} // namespace gr::recipes

#endif // GNURADIO_RECIPES_HDLCDEFRAME_HPP
