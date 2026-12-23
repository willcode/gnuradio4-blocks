add_ut_test(qa_Recipes)
# gnuradio-core provides the loader and the emitter. The shared block libraries register the interior registry ids that
# the recipes name when the test runs.
target_link_libraries(
  qa_Recipes
  PRIVATE gnuradio-core
          gnuradio4::gr-testing
          gnuradio4::GrAnalogBlocksShared
          gnuradio4::GrAx25BlocksShared
          gnuradio4::GrBasicBlocksShared
          gnuradio4::GrDigitalBlocksShared
          gnuradio4::GrFecBlocksShared
          gnuradio4::GrFileIoBlocksShared
          gnuradio4::GrFilterBlocksShared
          gnuradio4::GrMathBlocksShared
          gnuradio4::GrOfdmBlocksShared
          gnuradio4::GrSyncBlocksShared)
target_include_directories(qa_Recipes PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../tools"
                                              "${CMAKE_CURRENT_SOURCE_DIR}/../include")
set_tests_properties(qa_Recipes PROPERTIES ENVIRONMENT "RECIPES_SOURCE_PATH=${CMAKE_CURRENT_SOURCE_DIR}/..")

# The network family is optional. The recipes' socket legs are built only where it is present.
if(TARGET gnuradio4::GrNetworkBlocksShared)
  target_link_libraries(qa_Recipes PRIVATE gnuradio4::GrNetworkBlocksShared)
  target_compile_definitions(qa_Recipes PRIVATE GNURADIO4_HAVE_NETWORK_BLOCKS)
endif()

# The burst gate renders and modulates an AIS slot and takes it back through FskDemod into HdlcDeframe.
add_ut_test(qa_HdlcBursts)
target_link_libraries(
  qa_HdlcBursts
  PRIVATE gnuradio-core
          gnuradio4::gr-testing
          gr-ax25
          gr-basic
          gr-channel
          gr-digital
          gnuradio4::GrAnalogBlocksShared
          gnuradio4::GrAx25BlocksShared
          gnuradio4::GrBasicBlocksShared
          gnuradio4::GrChannelBlocksShared
          gnuradio4::GrDigitalBlocksShared
          gnuradio4::GrFilterBlocksShared
          gnuradio4::GrSyncBlocksShared)
set_tests_properties(qa_HdlcBursts PROPERTIES ENVIRONMENT "RECIPES_SOURCE_PATH=${CMAKE_CURRENT_SOURCE_DIR}/..")

# Under Emscripten the two tests read the recipes directory through Node's file system.
if(EMSCRIPTEN)
  target_link_options(qa_Recipes PRIVATE "SHELL:-s NODERAWFS=1")
  target_link_options(qa_HdlcBursts PRIVATE "SHELL:-s NODERAWFS=1")
endif()

# QamModulate into a matched filter at ideal timing and ConstellationDecoder returns the source bytes. The recipe
# directory is a plugin directory, where the loader reads index.yaml.
gr_add_graph_test(
  graph_recipes_qam_modulate_loopback
  graphs/qam-modulate-loopback.yaml
  PLUGIN_DIRS
  "${CMAKE_CURRENT_SOURCE_DIR}/.."
  $<TARGET_FILE_DIR:GrBasicBlocksShared>
  $<TARGET_FILE_DIR:GrDigitalBlocksShared>
  $<TARGET_FILE_DIR:GrFilterBlocksShared>
  $<TARGET_FILE_DIR:GrMathBlocksShared>)
