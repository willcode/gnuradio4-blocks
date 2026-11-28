# The source-tree cases read the graphs from a header generated here, which embeds the text of every graph file. A graph
# that changes reruns the configure step and regenerates the header.
file(
  GLOB
  _graphFiles
  CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/../graphs/*.yaml")
list(SORT _graphFiles)
set(GR4_EXAMPLE_GRAPH_ENTRIES "")
foreach(_graphFile IN LISTS _graphFiles)
  set_property(
    DIRECTORY
    APPEND
    PROPERTY CMAKE_CONFIGURE_DEPENDS "${_graphFile}")
  get_filename_component(_graphName "${_graphFile}" NAME)
  file(READ "${_graphFile}" _graphText)
  string(FIND "${_graphText}" ")gr4yaml\"" _delimiterAt)
  if(NOT
     _delimiterAt
     EQUAL
     -1)
    message(FATAL_ERROR "${_graphFile} holds the raw-string delimiter )gr4yaml\"")
  endif()
  string(APPEND GR4_EXAMPLE_GRAPH_ENTRIES "    ExampleGraph{\"${_graphName}\", R\"gr4yaml(${_graphText})gr4yaml\"},\n")
endforeach()
configure_file(ExampleGraphs.hpp.in "${CMAKE_CURRENT_BINARY_DIR}/ExampleGraphs.hpp" @ONLY)

add_ut_test(qa_ExampleGraphs)
target_link_libraries(
  qa_ExampleGraphs
  PRIVATE gnuradio-core
          gnuradio4::gr-basic
          gnuradio4::GrAnalogBlocksShared
          gnuradio4::GrBasicBlocksShared
          gnuradio4::GrChannelBlocksShared
          gnuradio4::GrFilterBlocksShared
          gnuradio4::GrMathBlocksShared
          gnuradio4::GrMeasurementBlocksShared)

# The install-layout case reads the files where the install rule puts them: a setup test installs this directory's
# component into a prefix inside the build tree, and ctest runs it before the qa. The case is left out where the host
# file system is not readable (Emscripten) and where an absolute data directory puts the files outside that prefix.
if(EMSCRIPTEN)
  message(STATUS "example graphs: the install-layout case is left out under Emscripten")
elseif(IS_ABSOLUTE "${CMAKE_INSTALL_DATADIR}")
  message(STATUS "example graphs: the install-layout case is left out, CMAKE_INSTALL_DATADIR is absolute")
else()
  set(GR4_EXAMPLE_GRAPHS_TEST_PREFIX "${CMAKE_CURRENT_BINARY_DIR}/install-layout")
  add_test(NAME qa_ExampleGraphsInstall COMMAND ${CMAKE_COMMAND} --install ${CMAKE_BINARY_DIR} --prefix
                                                ${GR4_EXAMPLE_GRAPHS_TEST_PREFIX} --component gr4-example-graphs)
  set_tests_properties(qa_ExampleGraphsInstall PROPERTIES FIXTURES_SETUP gr4_example_graphs_installed)
  set_tests_properties(qa_ExampleGraphsInstall PROPERTIES TIMEOUT 60)
  set_tests_properties(qa_ExampleGraphs PROPERTIES FIXTURES_REQUIRED gr4_example_graphs_installed)
  # the definition only selects the case; the directory reaches the run through the environment
  target_compile_definitions(qa_ExampleGraphs PRIVATE GR4_EXAMPLE_GRAPHS_INSTALL_CASE)
  set_tests_properties(
    qa_ExampleGraphs
    PROPERTIES ENVIRONMENT
               "INSTALLED_EXAMPLE_GRAPHS_PATH=${GR4_EXAMPLE_GRAPHS_TEST_PREFIX}/${GR4_EXAMPLE_GRAPHS_INSTALL_DIR}")
endif()
set_tests_properties(qa_ExampleGraphs PROPERTIES TIMEOUT 60)

# The composed-graph test uses blocks from most families and instantiates recipes through the generated recipe headers.
# The shared library of each family a graph names must be loaded. The ids inside a recipe then resolve in the global
# registry. The test is added where the shared library of every family it links exists.
if(TARGET gnuradio4::GrAnalogBlocksShared
   AND TARGET gnuradio4::GrAx25BlocksShared
   AND TARGET gnuradio4::GrBasicBlocksShared
   AND TARGET gnuradio4::GrChannelBlocksShared
   AND TARGET gnuradio4::GrDigitalBlocksShared
   AND TARGET gnuradio4::GrFecBlocksShared
   AND TARGET gnuradio4::GrFileIoBlocksShared
   AND TARGET gnuradio4::GrFilterBlocksShared
   AND TARGET gnuradio4::GrMathBlocksShared
   AND TARGET gnuradio4::GrSyncBlocksShared)
  add_ut_test(qa_ComposedGraphs)
  target_link_libraries(
    qa_ComposedGraphs
    PRIVATE gnuradio-core
            gnuradio4::gr-testing
            gnuradio4::GrAnalogBlocksShared
            gnuradio4::GrAx25BlocksShared
            gnuradio4::GrBasicBlocksShared
            gnuradio4::GrChannelBlocksShared
            gnuradio4::GrDigitalBlocksShared
            gnuradio4::GrFecBlocksShared
            gnuradio4::GrFileIoBlocksShared
            gnuradio4::GrFilterBlocksShared
            gnuradio4::GrMathBlocksShared
            gnuradio4::GrSyncBlocksShared)
  target_include_directories(qa_ComposedGraphs PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../../recipes/include")
  # The off-air captures are local to a machine. Their path reaches the test through its environment and not through a
  # graph file. An empty path means the machine has none, and the recording legs report a skip.
  set_property(
    TEST qa_ComposedGraphs
    APPEND
    PROPERTY ENVIRONMENT_MODIFICATION "GR4_SATELLITE_RECORDINGS_DIR=set:${GR4_SATELLITE_RECORDINGS_DIR}")
  set_property(TEST qa_ComposedGraphs PROPERTY SKIP_RETURN_CODE 77)
endif()
