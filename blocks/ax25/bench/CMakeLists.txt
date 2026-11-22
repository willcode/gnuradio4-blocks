# EXCLUDE_FROM_ALL keeps these benchmarks out of the default build. Build one by naming its target.
function(gr_add_ax25_benchmark BM_NAME)
  add_executable(${BM_NAME} EXCLUDE_FROM_ALL ${BM_NAME}.cpp)
  target_link_libraries(${BM_NAME} PRIVATE gnuradio-options gr-ax25 gr-testing)
endfunction()

gr_add_ax25_benchmark(bm_Ax25)
