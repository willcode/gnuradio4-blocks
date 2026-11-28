add_ut_test(qa_SpectralEstimate)
# A test that reaches SimdFFT builds at -O2. Its always_inline helpers need that inliner depth.
gr_pin_test_optimization(qa_SpectralEstimate -O2)
target_link_libraries(qa_SpectralEstimate PRIVATE gnuradio4::gr-measurement gnuradio4::gr-testing)

add_ut_test(qa_Detectors)
target_link_libraries(qa_Detectors PRIVATE gnuradio4::gr-measurement gnuradio4::gr-testing)

add_ut_test(qa_Kurtosis)
target_link_libraries(qa_Kurtosis PRIVATE gnuradio4::gr-measurement gnuradio4::gr-testing)

add_ut_test(qa_SpectralKurtosis)
gr_pin_test_optimization(qa_SpectralKurtosis -O2)
target_link_libraries(qa_SpectralKurtosis PRIVATE gnuradio4::gr-measurement gnuradio4::gr-testing)

add_ut_test(qa_PhaseUnwrap)
target_link_libraries(qa_PhaseUnwrap PRIVATE gnuradio4::gr-measurement gnuradio4::gr-testing)

add_ut_test(qa_PolarizationCombiner)
target_link_libraries(qa_PolarizationCombiner PRIVATE gnuradio4::gr-measurement gnuradio4::gr-testing)

add_ut_test(qa_Autocorrelation)
gr_pin_test_optimization(qa_Autocorrelation -O2)
target_link_libraries(qa_Autocorrelation PRIVATE gnuradio4::gr-measurement gnuradio4::gr-testing)

# The recorded-air cases, in their own executable because exit 77 is the status of a whole binary. Inside
# qa_Autocorrelation an absent recording would also skip the synthetic cases.
add_ut_test(qa_AutocorrelationRecording)
gr_pin_test_optimization(qa_AutocorrelationRecording -O2)
target_link_libraries(
  qa_AutocorrelationRecording
  PRIVATE gnuradio4::gr-measurement
          gnuradio4::gr-analog
          gnuradio4::gr-fileio
          gnuradio4::gr-testing)
set_property(
  TEST qa_AutocorrelationRecording
  APPEND
  PROPERTY ENVIRONMENT_MODIFICATION "GR4_RECORDINGS_DIR=set:${GR4_RECORDINGS_DIR}")
set_property(TEST qa_AutocorrelationRecording PROPERTY SKIP_RETURN_CODE 77)
