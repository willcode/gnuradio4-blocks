# Text-mode drawing for a terminal: the canvas (ImCanvas.hpp), the charts (ImChart.hpp), the graph-topology drawing
# (ImGraph.hpp), the DataSet charts (dataset/DataSetDraw.hpp), and the ImChartMonitor and ConsoleDebugSink sink blocks.
add_library(gnuradio-imchart INTERFACE)
add_library(gnuradio4::gnuradio-imchart ALIAS gnuradio-imchart)
target_include_directories(gnuradio-imchart INTERFACE $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include/>
                                                      $<INSTALL_INTERFACE:include/>)
target_link_libraries(gnuradio-imchart INTERFACE gnuradio4::gnuradio-core gnuradio4::gnuradio-algorithm)
install(
  TARGETS gnuradio-imchart
  EXPORT gnuradio4Targets
  COMPONENT Devel)
install(
  DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/include/gnuradio-4.0"
  DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
  COMPONENT Devel)

# GrImChartBlocks registers gr::blocks::testing::ImChartMonitor and gr::blocks::testing::ConsoleDebugSink; a graph file
# naming either loads where this plugin is on the plugin path
set(_imchart_static_library "")
if(EMSCRIPTEN)
  set(_imchart_static_library MAKE_STATIC_LIBRARY)
endif()
gr_add_block_library(
  GrImChartBlocks
  MAKE_SHARED_LIBRARY
  ${_imchart_static_library}
  HEADERS
  include/gnuradio-4.0/testing/ImChartMonitor.hpp
  LINK_LIBRARIES
  gnuradio4::gnuradio-imchart)

if(TARGET gnuradio4::GrImChartBlocksShared AND ENABLE_TESTING)
  add_subdirectory(test)
endif()
