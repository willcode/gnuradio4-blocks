add_ut_test(qa_BitPacking)
target_link_libraries(qa_BitPacking PRIVATE gr-math gr-testing)
add_ut_test(qa_Math)
target_link_libraries(qa_Math PRIVATE gr-math gr-testing)
add_ut_test(qa_MathMultiplyDivide)
target_link_libraries(qa_MathMultiplyDivide PRIVATE gr-math gr-testing)
add_ut_test(qa_MathConst)
target_link_libraries(qa_MathConst PRIVATE gr-math gr-testing)
add_ut_test(qa_ExpressionBlocks)
target_link_libraries(qa_ExpressionBlocks PRIVATE gr-math gr-basic gr-testing)
add_ut_test(qa_ExpressionBulk)
target_link_libraries(qa_ExpressionBulk PRIVATE gr-math gr-testing)
add_ut_test(qa_Rotator)
target_link_libraries(qa_Rotator PRIVATE gr-math gr-testing)
add_ut_test(qa_MovingAverage)
target_link_libraries(qa_MovingAverage PRIVATE gr-math gr-testing)
add_ut_test(qa_Unary)
target_link_libraries(qa_Unary PRIVATE gr-math-headers)

# one graph file per Unary alias, one for the forwarded tags, and three for an int16 scale, a complex scale and an
# offset alone; each chain a VectorSource into the alias into an ExpectSink
foreach(
  _alias
  negate
  abs
  conjugate
  square
  sqrt
  reciprocal
  exp
  log
  log10
  log2
  sin
  cos
  tan
  atan
  sinh
  cosh
  tanh
  power
  floor
  ceil
  round
  sign
  deg-to-rad
  rad-to-deg
  magnitude-squared
  angle
  real
  imag
  tags
  scale-int16
  scale-complex
  offset-float32)
  string(
    REPLACE "-"
            "_"
            _test
            "${_alias}")
  gr_add_graph_test(
    graph_math_unary_${_test}
    graphs/unary-${_alias}.yaml
    PLUGIN_DIRS
    $<TARGET_FILE_DIR:GrMathBlocksShared>)
endforeach()

# one graph file per Binary, Bits and Reduce alias and per Stream block: each chain one VectorSource per input of the
# block into the block into an ExpectSink; the packing round trip, UnpackBits into PackBits; and a Reduce and a Stream
# tag placement
foreach(
  _graph
  binary-multiply-conjugate
  binary-maximum
  binary-minimum
  binary-pow
  binary-atan2
  binary-hypot
  binary-modulo
  bits-and
  bits-or
  bits-xor
  bits-not
  bits-and-const
  bits-or-const
  bits-xor-const
  bits-shift-left
  bits-shift-right
  bits-pack-roundtrip
  reduce-sum
  reduce-mean
  reduce-max
  reduce-min
  reduce-argmax
  reduce-argmin
  reduce-mean-square
  reduce-rms
  reduce-tags
  stream-cumulative-sum
  stream-differentiate
  stream-multiply-by-matrix
  stream-dot-product
  stream-tags)
  string(
    REPLACE "-"
            "_"
            _test
            "${_graph}")
  gr_add_graph_test(
    graph_math_${_test}
    graphs/${_graph}.yaml
    PLUGIN_DIRS
    $<TARGET_FILE_DIR:GrMathBlocksShared>)
endforeach()
# the block refuses the settings of these two graphs; each case passes when the output names the refused key
gr_add_graph_test(
  graph_math_stream_matrix_bad_extents
  graphs/stream-matrix-bad-extents.yaml
  PASS_REGULAR_EXPRESSION
  "rows: "
  PLUGIN_DIRS
  $<TARGET_FILE_DIR:GrMathBlocksShared>)
gr_add_graph_test(
  graph_math_stream_dot_product_empty
  graphs/stream-dot-product-empty.yaml
  PASS_REGULAR_EXPRESSION
  "vector: "
  PLUGIN_DIRS
  $<TARGET_FILE_DIR:GrMathBlocksShared>)

# the bit packers and Rotator publish the tags past their last input once at the end-of-stream index
foreach(_graph bits-pack-end-tags rotator-end-tags)
  string(
    REPLACE "-"
            "_"
            _test
            "${_graph}")
  gr_add_graph_test(
    graph_math_${_test}
    graphs/${_graph}.yaml
    PLUGIN_DIRS
    $<TARGET_FILE_DIR:GrMathBlocksShared>)
endforeach()
