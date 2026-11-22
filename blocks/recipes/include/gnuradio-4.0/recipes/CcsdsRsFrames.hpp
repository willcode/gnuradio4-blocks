// Generated from blocks/recipes/CcsdsRsFrames.yaml, the source of truth. Do not edit.
// Regenerate with gr4-recipe-gen. qa_Recipes diffs this file against a fresh emission.
#ifndef GNURADIO_RECIPES_CCSDSRSFRAMES_HPP
#define GNURADIO_RECIPES_CCSDSRSFRAMES_HPP

#include <memory>
#include <string>
#include <utility>

#include <gnuradio-4.0/Graph.hpp>
#include <gnuradio-4.0/Graph_yaml_importer.hpp>
#include <gnuradio-4.0/PluginLoader.hpp>

namespace gr::recipes {

struct CcsdsRsFrames {
    struct Parameters {
        // Required parameters are constructor arguments. Omitting one is a compile error.
        // The loader enforces the same requirement at run time.
        Parameters(std::uint32_t frame_length_, std::uint32_t error_capability_, std::string code_, std::string basis_, std::uint32_t sync_errors_) : frame_length(std::move(frame_length_)), error_capability(std::move(error_capability_)), code(std::move(code_)), basis(std::move(basis_)), sync_errors(std::move(sync_errors_)) {}
        std::uint32_t frame_length; // transfer frame octets kI - Q, a multiple of interleave (required)
        std::uint32_t error_capability; // symbol-correction capability E per codeword, 16 or 8, agreeing with code (required)
        std::string code; // Reed-Solomon profile ccsds_255_223 (E = 16) or ccsds_255_239 (E = 8) (required)
        std::string basis; // symbol basis, conventional or dual (required)
        std::uint32_t sync_errors; // marker correlator max_errors in bits of the 32-bit ASM (required)
        std::uint32_t interleave = std::uint32_t{1}; // codewords I per codeblock, 1, 2, 3, 4, 5 or 8
    };

    [[nodiscard]] static const gr::detail::YamlDefinitionsLoader::Definition& definition() {
        static const gr::detail::YamlDefinitionsLoader::Definition kDefinition = [] {
            gr::detail::YamlDefinitionsLoader::Definition def;
            def.metadata.block_type = "gr::recipes::CcsdsRsFrames";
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
            m13[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("marker correlator max_errors in bits of the 32-bit ASM (required)"));
            m13[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("sync_errors"));
            m13[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("uint32"));
            e12 = gr::pmt::Value(std::move(m13));
            t3.push_back(std::move(e12));
            gr::pmt::Value e14;
            gr::property_map m15;
            m15[std::pmr::string("default")] = gr::pmt::Value(std::uint32_t{1});
            m15[std::pmr::string("doc")] = gr::pmt::Value(std::pmr::string("codewords I per codeblock, 1, 2, 3, 4, 5 or 8"));
            m15[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("interleave"));
            m15[std::pmr::string("type")] = gr::pmt::Value(std::pmr::string("uint32"));
            e14 = gr::pmt::Value(std::move(m15));
            t3.push_back(std::move(e14));
            m2[std::pmr::string("exported_parameters")] = gr::pmt::Value(std::move(t3));
            gr::property_map m16;
            gr::Tensor<gr::pmt::Value> t17;
            gr::pmt::Value e18;
            gr::property_map m19;
            m19[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::digital::PamSlicer<float32>"));
            gr::property_map m20;
            m20[std::pmr::string("n_levels")] = gr::pmt::Value(std::uint32_t{2});
            m20[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("slicer"));
            m19[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m20));
            e18 = gr::pmt::Value(std::move(m19));
            t17.push_back(std::move(e18));
            gr::pmt::Value e21;
            gr::property_map m22;
            m22[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::digital::AccessCodeCorrelator<uint8>"));
            gr::property_map m23;
            m23[std::pmr::string("access_code")] = gr::pmt::Value(std::pmr::string("00011010110011111111110000011101"));
            m23[std::pmr::string("max_errors")] = gr::pmt::Value(std::pmr::string("=sync_errors"));
            m23[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("asm_correlator"));
            m23[std::pmr::string("trigger_label")] = gr::pmt::Value(std::pmr::string("ccsds_asm"));
            m22[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m23));
            e21 = gr::pmt::Value(std::move(m22));
            t17.push_back(std::move(e21));
            gr::pmt::Value e24;
            gr::property_map m25;
            m25[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::digital::PacketFramer<uint8>"));
            gr::property_map m26;
            m26[std::pmr::string("fixed_payload_items")] = gr::pmt::Value(std::pmr::string("=(frame_length + 2 * error_capability * interleave) * 8"));
            m26[std::pmr::string("header_format")] = gr::pmt::Value(std::pmr::string("fixed_length"));
            m26[std::pmr::string("max_payload_items")] = gr::pmt::Value(std::pmr::string("=(frame_length + 2 * error_capability * interleave) * 8"));
            m26[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("codeblock"));
            m26[std::pmr::string("trigger")] = gr::pmt::Value(std::pmr::string("ccsds_asm"));
            m25[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m26));
            e24 = gr::pmt::Value(std::move(m25));
            t17.push_back(std::move(e24));
            gr::pmt::Value e27;
            gr::property_map m28;
            m28[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::digital::AdditiveScrambler<gr::DataSet<uint8>>"));
            gr::property_map m29;
            m29[std::pmr::string("bits_per_item")] = gr::pmt::Value(std::uint32_t{1});
            m29[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("derandomizer"));
            m29[std::pmr::string("seed")] = gr::pmt::Value(std::pmr::string("11111111"));
            m29[std::pmr::string("taps")] = gr::pmt::Value(std::pmr::string("1,3,5,8"));
            m28[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m29));
            e27 = gr::pmt::Value(std::move(m28));
            t17.push_back(std::move(e27));
            gr::pmt::Value e30;
            gr::property_map m31;
            m31[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::math::RecordRepackBits"));
            gr::property_map m32;
            m32[std::pmr::string("bits_in")] = gr::pmt::Value(std::uint32_t{1});
            m32[std::pmr::string("bits_out")] = gr::pmt::Value(std::uint32_t{8});
            m32[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("packer"));
            m32[std::pmr::string("output_bit_order")] = gr::pmt::Value(std::pmr::string("msb_first"));
            m31[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m32));
            e30 = gr::pmt::Value(std::move(m31));
            t17.push_back(std::move(e30));
            gr::pmt::Value e33;
            gr::property_map m34;
            m34[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("gr::blocks::fec::RsDecode"));
            gr::property_map m35;
            m35[std::pmr::string("basis")] = gr::pmt::Value(std::pmr::string("=basis"));
            m35[std::pmr::string("code")] = gr::pmt::Value(std::pmr::string("=code"));
            m35[std::pmr::string("interleave")] = gr::pmt::Value(std::pmr::string("=interleave"));
            m35[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("rs"));
            m35[std::pmr::string("pad")] = gr::pmt::Value(std::pmr::string("=(255 - 2 * error_capability) - frame_length / interleave"));
            m35[std::pmr::string("roots")] = gr::pmt::Value(std::pmr::string("=2 * error_capability"));
            m34[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m35));
            e33 = gr::pmt::Value(std::move(m34));
            t17.push_back(std::move(e33));
            m16[std::pmr::string("blocks")] = gr::pmt::Value(std::move(t17));
            gr::Tensor<gr::pmt::Value> t36;
            gr::pmt::Value e37;
            gr::Tensor<gr::pmt::Value> t38;
            gr::pmt::Value e39;
            e39 = gr::pmt::Value(std::pmr::string("slicer"));
            t38.push_back(std::move(e39));
            gr::pmt::Value e40;
            e40 = gr::pmt::Value(std::int64_t{0});
            t38.push_back(std::move(e40));
            gr::pmt::Value e41;
            e41 = gr::pmt::Value(std::pmr::string("asm_correlator"));
            t38.push_back(std::move(e41));
            gr::pmt::Value e42;
            e42 = gr::pmt::Value(std::int64_t{0});
            t38.push_back(std::move(e42));
            e37 = gr::pmt::Value(std::move(t38));
            t36.push_back(std::move(e37));
            gr::pmt::Value e43;
            gr::Tensor<gr::pmt::Value> t44;
            gr::pmt::Value e45;
            e45 = gr::pmt::Value(std::pmr::string("asm_correlator"));
            t44.push_back(std::move(e45));
            gr::pmt::Value e46;
            e46 = gr::pmt::Value(std::int64_t{0});
            t44.push_back(std::move(e46));
            gr::pmt::Value e47;
            e47 = gr::pmt::Value(std::pmr::string("codeblock"));
            t44.push_back(std::move(e47));
            gr::pmt::Value e48;
            e48 = gr::pmt::Value(std::int64_t{0});
            t44.push_back(std::move(e48));
            e43 = gr::pmt::Value(std::move(t44));
            t36.push_back(std::move(e43));
            gr::pmt::Value e49;
            gr::Tensor<gr::pmt::Value> t50;
            gr::pmt::Value e51;
            e51 = gr::pmt::Value(std::pmr::string("codeblock"));
            t50.push_back(std::move(e51));
            gr::pmt::Value e52;
            e52 = gr::pmt::Value(std::int64_t{0});
            t50.push_back(std::move(e52));
            gr::pmt::Value e53;
            e53 = gr::pmt::Value(std::pmr::string("derandomizer"));
            t50.push_back(std::move(e53));
            gr::pmt::Value e54;
            e54 = gr::pmt::Value(std::int64_t{0});
            t50.push_back(std::move(e54));
            e49 = gr::pmt::Value(std::move(t50));
            t36.push_back(std::move(e49));
            gr::pmt::Value e55;
            gr::Tensor<gr::pmt::Value> t56;
            gr::pmt::Value e57;
            e57 = gr::pmt::Value(std::pmr::string("derandomizer"));
            t56.push_back(std::move(e57));
            gr::pmt::Value e58;
            e58 = gr::pmt::Value(std::int64_t{0});
            t56.push_back(std::move(e58));
            gr::pmt::Value e59;
            e59 = gr::pmt::Value(std::pmr::string("packer"));
            t56.push_back(std::move(e59));
            gr::pmt::Value e60;
            e60 = gr::pmt::Value(std::int64_t{0});
            t56.push_back(std::move(e60));
            e55 = gr::pmt::Value(std::move(t56));
            t36.push_back(std::move(e55));
            gr::pmt::Value e61;
            gr::Tensor<gr::pmt::Value> t62;
            gr::pmt::Value e63;
            e63 = gr::pmt::Value(std::pmr::string("packer"));
            t62.push_back(std::move(e63));
            gr::pmt::Value e64;
            e64 = gr::pmt::Value(std::int64_t{0});
            t62.push_back(std::move(e64));
            gr::pmt::Value e65;
            e65 = gr::pmt::Value(std::pmr::string("rs"));
            t62.push_back(std::move(e65));
            gr::pmt::Value e66;
            e66 = gr::pmt::Value(std::int64_t{0});
            t62.push_back(std::move(e66));
            e61 = gr::pmt::Value(std::move(t62));
            t36.push_back(std::move(e61));
            m16[std::pmr::string("connections")] = gr::pmt::Value(std::move(t36));
            gr::Tensor<gr::pmt::Value> t67;
            gr::pmt::Value e68;
            gr::Tensor<gr::pmt::Value> t69;
            gr::pmt::Value e70;
            e70 = gr::pmt::Value(std::pmr::string("slicer"));
            t69.push_back(std::move(e70));
            gr::pmt::Value e71;
            e71 = gr::pmt::Value(std::pmr::string("INPUT"));
            t69.push_back(std::move(e71));
            gr::pmt::Value e72;
            e72 = gr::pmt::Value(std::pmr::string("in"));
            t69.push_back(std::move(e72));
            gr::pmt::Value e73;
            e73 = gr::pmt::Value(std::pmr::string("in"));
            t69.push_back(std::move(e73));
            e68 = gr::pmt::Value(std::move(t69));
            t67.push_back(std::move(e68));
            gr::pmt::Value e74;
            gr::Tensor<gr::pmt::Value> t75;
            gr::pmt::Value e76;
            e76 = gr::pmt::Value(std::pmr::string("rs"));
            t75.push_back(std::move(e76));
            gr::pmt::Value e77;
            e77 = gr::pmt::Value(std::pmr::string("OUTPUT"));
            t75.push_back(std::move(e77));
            gr::pmt::Value e78;
            e78 = gr::pmt::Value(std::pmr::string("out"));
            t75.push_back(std::move(e78));
            gr::pmt::Value e79;
            e79 = gr::pmt::Value(std::pmr::string("out"));
            t75.push_back(std::move(e79));
            e74 = gr::pmt::Value(std::move(t75));
            t67.push_back(std::move(e74));
            m16[std::pmr::string("exported_ports")] = gr::pmt::Value(std::move(t67));
            m2[std::pmr::string("graph")] = gr::pmt::Value(std::move(m16));
            m2[std::pmr::string("id")] = gr::pmt::Value(std::pmr::string("SUBGRAPH"));
            gr::property_map m80;
            m80[std::pmr::string("name")] = gr::pmt::Value(std::pmr::string("ccsds_rs_frames"));
            m2[std::pmr::string("parameters")] = gr::pmt::Value(std::move(m80));
            e1 = gr::pmt::Value(std::move(m2));
            t0.push_back(std::move(e1));
            def.definition[std::pmr::string("blocks")] = gr::pmt::Value(std::move(t0));
            gr::property_map m81;
            m81[std::pmr::string("block_type")] = gr::pmt::Value(std::pmr::string("gr::recipes::CcsdsRsFrames"));
            m81[std::pmr::string("plugin_author")] = gr::pmt::Value(std::pmr::string("gnuradio4 recipes"));
            m81[std::pmr::string("plugin_license")] = gr::pmt::Value(std::pmr::string("MIT"));
            m81[std::pmr::string("plugin_name")] = gr::pmt::Value(std::pmr::string("GrRecipes"));
            m81[std::pmr::string("plugin_version")] = gr::pmt::Value(std::pmr::string("2026-09-02"));
            def.definition[std::pmr::string("definition_metadata")] = gr::pmt::Value(std::move(m81));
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

#endif // GNURADIO_RECIPES_CCSDSRSFRAMES_HPP
