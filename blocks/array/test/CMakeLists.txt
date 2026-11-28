add_ut_test(qa_ArrayBlocks)
target_link_libraries(qa_ArrayBlocks PRIVATE gr-array gr-testing)

# each graph file runs hand-worked values through an array block into ExpectSinks
foreach(
  _case
  linear-combine-identity
  linear-combine-subtract
  linear-combine-rotate
  linear-combine-mixing
  linear-combine-weights-tag
  calibration-gain-delay)
  string(
    REPLACE "-"
            "_"
            _test
            "${_case}")
  gr_add_graph_test(
    graph_array_${_test}
    graphs/${_case}.yaml
    PLUGIN_DIRS
    $<TARGET_FILE_DIR:GrArrayBlocksShared>)
endforeach()
