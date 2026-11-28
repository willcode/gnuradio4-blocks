add_ut_test(qa_Agc)
target_link_libraries(qa_Agc PRIVATE gr-analog gr-testing)
add_ut_test(qa_FmEmphasis)
target_link_libraries(qa_FmEmphasis PRIVATE gr-analog gr-testing)
add_ut_test(qa_QuadratureDemod)
target_link_libraries(qa_QuadratureDemod PRIVATE gr-analog gr-testing)
add_ut_test(qa_PowerSquelch)
target_link_libraries(qa_PowerSquelch PRIVATE gr-analog gr-testing)
add_ut_test(qa_CtcssSquelch)
target_link_libraries(qa_CtcssSquelch PRIVATE gr-analog gr-testing)
add_ut_test(qa_SimpleSquelch)
target_link_libraries(qa_SimpleSquelch PRIVATE gr-analog gr-testing)
add_ut_test(qa_PowerMeter)
gr_pin_test_optimization(qa_PowerMeter BUILD_TYPE)
target_link_libraries(qa_PowerMeter PRIVATE gr-analog gr-testing)
add_ut_test(qa_NoiseBlanker)
gr_pin_test_optimization(qa_NoiseBlanker BUILD_TYPE)
target_link_libraries(qa_NoiseBlanker PRIVATE gr-analog gr-testing)
add_ut_test(qa_HardLimiter)
target_link_libraries(qa_HardLimiter PRIVATE gr-analog gr-testing)
add_ut_test(qa_FrequencyModulator)
target_link_libraries(qa_FrequencyModulator PRIVATE gr-analog gr-testing)

# each graph file runs hand-worked values through the modulator or the VCO into ExpectSinks
foreach(_case frequency-modulator-demod frequency-modulator-retune vco-frequency)
  string(
    REPLACE "-"
            "_"
            _test
            "${_case}")
  gr_add_graph_test(
    graph_analog_${_test}
    graphs/${_case}.yaml
    PLUGIN_DIRS
    $<TARGET_FILE_DIR:GrAnalogBlocksShared>
    $<TARGET_FILE_DIR:GrBasicBlocksShared>)
endforeach()
