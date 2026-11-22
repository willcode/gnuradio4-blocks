// Generated from blocks/recipes/CcsdsConcatenatedFrames.yaml, the source of truth. Do not edit.
// Regenerate with gr4-recipe-gen. qa_Recipes diffs this file against a fresh emission.
#ifndef GNURADIO_RECIPES_CCSDSCONCATENATEDFRAMES_HPP
#define GNURADIO_RECIPES_CCSDSCONCATENATEDFRAMES_HPP

#include <memory>
#include <string>
#include <utility>

#include <gnuradio-4.0/Graph.hpp>
#include <gnuradio-4.0/Graph_yaml_importer.hpp>
#include <gnuradio-4.0/PluginLoader.hpp>

namespace gr::recipes {

struct CcsdsConcatenatedFrames {
    struct Parameters {
        // Required parameters are constructor arguments. Omitting one is a compile error.
        // The loader enforces the same requirement at run time.
        Parameters(std::uint32_t frame_length_, std::uint32_t error_capability_, std::string code_, std::string basis_, std::string convolutional_, std::string encoded_marker_, std::uint32_t sync_errors_) : frame_length(std::move(frame_length_)), error_capability(std::move(error_capability_)), code(std::move(code_)), basis(std::move(basis_)), convolutional(std::move(convolutional_)), encoded_marker(std::move(encoded_marker_)), sync_errors(std::move(sync_errors_)) {}
        std::uint32_t frame_length; // transfer frame octets kI - Q, a multiple of interleave (required)
        std::uint32_t error_capability; // symbol-correction capability E per codeword, 16 or 8, agreeing with code (required)
        std::string code; // Reed-Solomon profile ccsds_255_223 (E = 16) or ccsds_255_239 (E = 8) (required)
        std::string basis; // symbol basis, conventional or dual (required)
        std::string convolutional; // inner code convention (required), ccsds, ccsds_uninverted, nasa_dsn or nasa_dsn_uninverted
        std::string encoded_marker; // the marker's 52 state-independent encoded symbols (required)
        std::uint32_t sync_errors; // correlator max_errors in raw channel symbols of the 52-symbol word (required)
        std::uint32_t interleave = std::uint32_t{1}; // codewords I per codeblock, 1, 2, 3, 4, 5 or 8
    };

    [[nodiscard]] static const gr::detail::YamlDefinitionsLoader::Definition& definition() {
        static const gr::detail::YamlDefinitionsLoader::Definition kDefinition = [] {
            gr::detail::YamlDefinitionsLoader::Definition def;
            def.metadata.block_type = "gr::recipes::CcsdsConcatenatedFrames";
            gr::Tensor<gr::pmt::Value> t0;
            gr::pmt::Value e1;
            gr::property_map m2;
            gr::Tensor<gr::pmt::Value> t3;
            gr::pmt::Value e4;
            gr::property_map m5;
            m5[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("transfer frame octets kI - Q, a multiple of interleave (required)"));
            m5[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("frame_length"));
            m5[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("uint32"));
            e4 = gr::pmt::Value(std::move(m5));
            t3.push_back(std::move(e4));
            gr::pmt::Value e6;
            gr::property_map m7;
            m7[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("symbol-correction capability E per codeword, 16 or 8, agreeing with code (required)"));
            m7[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("error_capability"));
            m7[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("uint32"));
            e6 = gr::pmt::Value(std::move(m7));
            t3.push_back(std::move(e6));
            gr::pmt::Value e8;
            gr::property_map m9;
            m9[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("Reed-Solomon profile ccsds_255_223 (E = 16) or ccsds_255_239 (E = 8) (required)"));
            m9[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("code"));
            m9[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("string"));
            e8 = gr::pmt::Value(std::move(m9));
            t3.push_back(std::move(e8));
            gr::pmt::Value e10;
            gr::property_map m11;
            m11[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("symbol basis, conventional or dual (required)"));
            m11[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("basis"));
            m11[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("string"));
            e10 = gr::pmt::Value(std::move(m11));
            t3.push_back(std::move(e10));
            gr::pmt::Value e12;
            gr::property_map m13;
            m13[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("inner code convention (required), ccsds, ccsds_uninverted, nasa_dsn or nasa_dsn_uninverted"));
            m13[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("convolutional"));
            m13[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("string"));
            e12 = gr::pmt::Value(std::move(m13));
            t3.push_back(std::move(e12));
            gr::pmt::Value e14;
            gr::property_map m15;
            m15[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("the marker's 52 state-independent encoded symbols (required)"));
            m15[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("encoded_marker"));
            m15[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("string"));
            e14 = gr::pmt::Value(std::move(m15));
            t3.push_back(std::move(e14));
            gr::pmt::Value e16;
            gr::property_map m17;
            m17[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("correlator max_errors in raw channel symbols of the 52-symbol word (required)"));
            m17[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("sync_errors"));
            m17[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("uint32"));
            e16 = gr::pmt::Value(std::move(m17));
            t3.push_back(std::move(e16));
            gr::pmt::Value e18;
            gr::property_map m19;
            m19[std::pmr::string("default")] = gr::pmt::Value(std::uint32_t{1});
            m19[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("codewords I per codeblock, 1, 2, 3, 4, 5 or 8"));
            m19[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("interleave"));
            m19[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("uint32"));
            e18 = gr::pmt::Value(std::move(m19));
            t3.push_back(std::move(e18));
            m2[std::pmr::string("exported_parameters")] = gr::pmt::Value(std::move(t3));
            gr::property_map m20;
            gr::Tensor<gr::pmt::Value> t21;
            gr::pmt::Value e22;
            gr::property_map m23;
            m23[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::digital::AccessCodeCorrelator<float32>"));
            gr::property_map m24;
            m24[std::pmr::string("access_code")] = gr::pmt::Value(std::pmr::string("=encoded_marker"));
            m24[std::pmr::string("max_errors")] = gr::pmt::Value(std::pmr::string("=sync_errors"));
            m24[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("marker"));
            m24[std::pmr::string("tag_at")] = gr::pmt::Value(std::pmr::string("code_start"));
            m24[std::pmr::string("trigger_label")] = gr::pmt::Value(std::pmr::string("ccsds_asm_symbols"));
            m23[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m24));
            e22 = gr::pmt::Value(std::move(m23));
            t21.push_back(std::move(e22));
            gr::pmt::Value e25;
            gr::property_map m26;
            m26[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::digital::PacketFramer<float32>"));
            gr::property_map m27;
            m27[std::pmr::string("fixed_payload_items")] = gr::pmt::Value(std::pmr::string("=52 + (frame_length + 2 * error_capability * interleave) * 16 + 12"));
            m27[std::pmr::string("header_format")] = gr::pmt::Value(std::pmr::string("fixed_length"));
            m27[std::pmr::string("max_payload_items")] = gr::pmt::Value(std::pmr::string("=52 + (frame_length + 2 * error_capability * interleave) * 16 + 12"));
            m27[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("symbol_record"));
            m27[std::pmr::string("trigger")] = gr::pmt::Value(std::pmr::string("ccsds_asm_symbols"));
            m26[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m27));
            e25 = gr::pmt::Value(std::move(m26));
            t21.push_back(std::move(e25));
            gr::pmt::Value e28;
            gr::property_map m29;
            m29[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::fec::ViterbiDecodeSoft"));
            gr::property_map m30;
            m30[std::pmr::string("code")] = gr::pmt::Value(std::pmr::string("=convolutional"));
            m30[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("inner"));
            m30[std::pmr::string("termination")] = gr::pmt::Value(std::pmr::string("open"));
            m29[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m30));
            e28 = gr::pmt::Value(std::move(m29));
            t21.push_back(std::move(e28));
            gr::pmt::Value e31;
            gr::property_map m32;
            m32[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::basic::RecordTrim"));
            gr::property_map m33;
            m33[std::pmr::string("drop_head")] = gr::pmt::Value(std::uint32_t{26});
            m33[std::pmr::string("drop_tail")] = gr::pmt::Value(std::uint32_t{6});
            m33[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("trim"));
            m32[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m33));
            e31 = gr::pmt::Value(std::move(m32));
            t21.push_back(std::move(e31));
            gr::pmt::Value e34;
            gr::property_map m35;
            m35[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::digital::AdditiveScrambler<gr::DataSet<uint8>>"));
            gr::property_map m36;
            m36[std::pmr::string("bits_per_item")] = gr::pmt::Value(std::uint32_t{1});
            m36[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("derandomizer"));
            m36[std::pmr::string("seed")] = gr::pmt::Value(std::pmr::string("11111111"));
            m36[std::pmr::string("taps")] = gr::pmt::Value(std::pmr::string("1,3,5,8"));
            m35[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m36));
            e34 = gr::pmt::Value(std::move(m35));
            t21.push_back(std::move(e34));
            gr::pmt::Value e37;
            gr::property_map m38;
            m38[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::math::RecordRepackBits"));
            gr::property_map m39;
            m39[std::pmr::string("bits_in")] = gr::pmt::Value(std::uint32_t{1});
            m39[std::pmr::string("bits_out")] = gr::pmt::Value(std::uint32_t{8});
            m39[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("packer"));
            m39[std::pmr::string("output_bit_order")] = gr::pmt::Value(std::pmr::string("msb_first"));
            m38[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m39));
            e37 = gr::pmt::Value(std::move(m38));
            t21.push_back(std::move(e37));
            gr::pmt::Value e40;
            gr::property_map m41;
            m41[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::fec::RsDecode"));
            gr::property_map m42;
            m42[std::pmr::string("basis")] = gr::pmt::Value(std::pmr::string("=basis"));
            m42[std::pmr::string("code")] = gr::pmt::Value(std::pmr::string("=code"));
            m42[std::pmr::string("interleave")] = gr::pmt::Value(std::pmr::string("=interleave"));
            m42[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("rs"));
            m42[std::pmr::string("pad")] = gr::pmt::Value(std::pmr::string("=(255 - 2 * error_capability) - frame_length / interleave"));
            m42[std::pmr::string("roots")] = gr::pmt::Value(std::pmr::string("=2 * error_capability"));
            m41[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m42));
            e40 = gr::pmt::Value(std::move(m41));
            t21.push_back(std::move(e40));
            m20[std::pmr::string("blocks")] = gr::pmt::Value(std::move(t21));
            gr::Tensor<gr::pmt::Value> t43;
            gr::pmt::Value e44;
            gr::Tensor<gr::pmt::Value> t45;
            gr::pmt::Value e46;
            e46 = gr::pmt::Value(std::pmr::string("marker"));
            t45.push_back(std::move(e46));
            gr::pmt::Value e47;
            e47 = gr::pmt::Value(std::int64_t{0});
            t45.push_back(std::move(e47));
            gr::pmt::Value e48;
            e48 = gr::pmt::Value(std::pmr::string("symbol_record"));
            t45.push_back(std::move(e48));
            gr::pmt::Value e49;
            e49 = gr::pmt::Value(std::int64_t{0});
            t45.push_back(std::move(e49));
            e44 = gr::pmt::Value(std::move(t45));
            t43.push_back(std::move(e44));
            gr::pmt::Value e50;
            gr::Tensor<gr::pmt::Value> t51;
            gr::pmt::Value e52;
            e52 = gr::pmt::Value(std::pmr::string("symbol_record"));
            t51.push_back(std::move(e52));
            gr::pmt::Value e53;
            e53 = gr::pmt::Value(std::int64_t{0});
            t51.push_back(std::move(e53));
            gr::pmt::Value e54;
            e54 = gr::pmt::Value(std::pmr::string("inner"));
            t51.push_back(std::move(e54));
            gr::pmt::Value e55;
            e55 = gr::pmt::Value(std::int64_t{0});
            t51.push_back(std::move(e55));
            e50 = gr::pmt::Value(std::move(t51));
            t43.push_back(std::move(e50));
            gr::pmt::Value e56;
            gr::Tensor<gr::pmt::Value> t57;
            gr::pmt::Value e58;
            e58 = gr::pmt::Value(std::pmr::string("inner"));
            t57.push_back(std::move(e58));
            gr::pmt::Value e59;
            e59 = gr::pmt::Value(std::int64_t{0});
            t57.push_back(std::move(e59));
            gr::pmt::Value e60;
            e60 = gr::pmt::Value(std::pmr::string("trim"));
            t57.push_back(std::move(e60));
            gr::pmt::Value e61;
            e61 = gr::pmt::Value(std::int64_t{0});
            t57.push_back(std::move(e61));
            e56 = gr::pmt::Value(std::move(t57));
            t43.push_back(std::move(e56));
            gr::pmt::Value e62;
            gr::Tensor<gr::pmt::Value> t63;
            gr::pmt::Value e64;
            e64 = gr::pmt::Value(std::pmr::string("trim"));
            t63.push_back(std::move(e64));
            gr::pmt::Value e65;
            e65 = gr::pmt::Value(std::int64_t{0});
            t63.push_back(std::move(e65));
            gr::pmt::Value e66;
            e66 = gr::pmt::Value(std::pmr::string("derandomizer"));
            t63.push_back(std::move(e66));
            gr::pmt::Value e67;
            e67 = gr::pmt::Value(std::int64_t{0});
            t63.push_back(std::move(e67));
            e62 = gr::pmt::Value(std::move(t63));
            t43.push_back(std::move(e62));
            gr::pmt::Value e68;
            gr::Tensor<gr::pmt::Value> t69;
            gr::pmt::Value e70;
            e70 = gr::pmt::Value(std::pmr::string("derandomizer"));
            t69.push_back(std::move(e70));
            gr::pmt::Value e71;
            e71 = gr::pmt::Value(std::int64_t{0});
            t69.push_back(std::move(e71));
            gr::pmt::Value e72;
            e72 = gr::pmt::Value(std::pmr::string("packer"));
            t69.push_back(std::move(e72));
            gr::pmt::Value e73;
            e73 = gr::pmt::Value(std::int64_t{0});
            t69.push_back(std::move(e73));
            e68 = gr::pmt::Value(std::move(t69));
            t43.push_back(std::move(e68));
            gr::pmt::Value e74;
            gr::Tensor<gr::pmt::Value> t75;
            gr::pmt::Value e76;
            e76 = gr::pmt::Value(std::pmr::string("packer"));
            t75.push_back(std::move(e76));
            gr::pmt::Value e77;
            e77 = gr::pmt::Value(std::int64_t{0});
            t75.push_back(std::move(e77));
            gr::pmt::Value e78;
            e78 = gr::pmt::Value(std::pmr::string("rs"));
            t75.push_back(std::move(e78));
            gr::pmt::Value e79;
            e79 = gr::pmt::Value(std::int64_t{0});
            t75.push_back(std::move(e79));
            e74 = gr::pmt::Value(std::move(t75));
            t43.push_back(std::move(e74));
            m20[std::pmr::string("connections")] = gr::pmt::Value(std::move(t43));
            gr::Tensor<gr::pmt::Value> t80;
            gr::pmt::Value e81;
            gr::Tensor<gr::pmt::Value> t82;
            gr::pmt::Value e83;
            e83 = gr::pmt::Value(std::pmr::string("marker"));
            t82.push_back(std::move(e83));
            gr::pmt::Value e84;
            e84 = gr::pmt::Value(std::pmr::string("INPUT"));
            t82.push_back(std::move(e84));
            gr::pmt::Value e85;
            e85 = gr::pmt::Value(std::pmr::string("in"));
            t82.push_back(std::move(e85));
            gr::pmt::Value e86;
            e86 = gr::pmt::Value(std::pmr::string("in"));
            t82.push_back(std::move(e86));
            e81 = gr::pmt::Value(std::move(t82));
            t80.push_back(std::move(e81));
            gr::pmt::Value e87;
            gr::Tensor<gr::pmt::Value> t88;
            gr::pmt::Value e89;
            e89 = gr::pmt::Value(std::pmr::string("rs"));
            t88.push_back(std::move(e89));
            gr::pmt::Value e90;
            e90 = gr::pmt::Value(std::pmr::string("OUTPUT"));
            t88.push_back(std::move(e90));
            gr::pmt::Value e91;
            e91 = gr::pmt::Value(std::pmr::string("out"));
            t88.push_back(std::move(e91));
            gr::pmt::Value e92;
            e92 = gr::pmt::Value(std::pmr::string("out"));
            t88.push_back(std::move(e92));
            e87 = gr::pmt::Value(std::move(t88));
            t80.push_back(std::move(e87));
            m20[std::pmr::string("exported_ports")] = gr::pmt::Value(std::move(t80));
            m2[std::pmr::string("graph")] = gr::pmt::Value(std::move(m20));
            m2[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("SUBGRAPH"));
            gr::property_map m93;
            m93[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("ccsds_concatenated_frames"));
            m2[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m93));
            e1 = gr::pmt::Value(std::move(m2));
            t0.push_back(std::move(e1));
            def.definition[std::pmr::string("blocks")] = gr::pmt::Value(std::move(t0));
            gr::property_map m94;
            m94[std::pmr::string("block_type")] = gr::pmt::Value(std::pmr::string("gr::recipes::CcsdsConcatenatedFrames"));
            m94[std::pmr::string("plugin_author")] = gr::pmt::Value(std::pmr::string("gnuradio4 recipes"));
            m94[std::pmr::string("plugin_license")] = gr::pmt::Value(std::pmr::string("MIT"));
            m94[std::pmr::string("plugin_name")] = gr::pmt::Value(std::pmr::string("GrRecipes"));
            m94[std::pmr::string("plugin_version")] = gr::pmt::Value(std::pmr::string("2026-09-02"));
            def.definition[std::pmr::string("definition_metadata")] = gr::pmt::Value(std::move(m94));
            return def;
        }();
        return kDefinition;
    }

    // Builds the composite through the loader's instantiation path and adds it to `graph`.
    // The bindings attach as they do in the loader, and live parameter changes behave the same.
    // No YAML is parsed and no file is read.
    static std::shared_ptr<gr::BlockModel> emplace(gr::Graph& graph, Parameters parameters) {
        gr::property_map values;
        values[std::pmr::string("frame_length")] = parameters.frame_length;
        values[std::pmr::string("error_capability")] = parameters.error_capability;
        values[std::pmr::string("code")] = std::pmr::string(parameters.code);
        values[std::pmr::string("basis")] = std::pmr::string(parameters.basis);
        values[std::pmr::string("convolutional")] = std::pmr::string(parameters.convolutional);
        values[std::pmr::string("encoded_marker")] = std::pmr::string(parameters.encoded_marker);
        values[std::pmr::string("sync_errors")] = parameters.sync_errors;
        values[std::pmr::string("interleave")] = parameters.interleave;
        auto composite = gr::detail::instantiateBlockFromYamlDefinition(gr::globalPluginLoader(), definition(), values);
        if (!composite.has_value()) {
            return nullptr;
        }
        return graph.addBlock(*composite);
    }
};

} // namespace gr::recipes

#endif // GNURADIO_RECIPES_CCSDSCONCATENATEDFRAMES_HPP
