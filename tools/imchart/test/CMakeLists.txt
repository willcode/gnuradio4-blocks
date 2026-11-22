add_ut_test(qa_ImCanvas)
target_link_libraries(qa_ImCanvas PRIVATE gnuradio-imchart)
add_ut_test(qa_ImChart)
target_link_libraries(qa_ImChart PRIVATE gnuradio-imchart)
add_ut_test(qa_ImGraph)
target_link_libraries(qa_ImGraph PRIVATE gnuradio-imchart)

add_ut_test(qa_UI_Integration)
target_link_libraries(qa_UI_Integration PRIVATE gnuradio-imchart gr-testing gr-basic)

add_executable(example_ImChart example_ImChart.cpp)
target_link_libraries(example_ImChart PRIVATE gnuradio-imchart)

# a graph file names the monitor by its registered names and finds it in this directory's plugin
gr_add_graph_test(
  graph_imchart_monitor_names
  graphs/monitor-names.yaml
  PLUGIN_DIRS
  "$<TARGET_FILE_DIR:GrImChartBlocksShared>")
