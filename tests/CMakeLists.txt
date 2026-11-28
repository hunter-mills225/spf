find_package(Threads REQUIRED)

add_executable(ring_buffer_test ring_buffer_test.cpp)
target_link_libraries(ring_buffer_test PRIVATE spf_headers Threads::Threads)

foreach(test_case IN ITEMS capacity empty_and_full reservations wraparound spsc_fifo)
    add_test(NAME ring_buffer.${test_case} COMMAND ring_buffer_test ${test_case})
endforeach()

# A broken producer or consumer can leave the other waiting for progress.
set_tests_properties(ring_buffer.spsc_fifo PROPERTIES TIMEOUT 10)

foreach(test_case IN ITEMS sample_formats sample_type_traits block_ports single_connection flow_graph_simple)
    add_executable(${test_case}_test ${test_case}_test.cpp)
    target_link_libraries(${test_case}_test PRIVATE spf_headers)
    add_test(NAME core.${test_case} COMMAND ${test_case}_test)
endforeach()

add_executable(gain_test gain_test.cpp)
target_link_libraries(gain_test PRIVATE spf_headers)
add_test(NAME dsp.gain COMMAND gain_test)

add_executable(fir_filter_test fir_filter_test.cpp)
target_link_libraries(fir_filter_test PRIVATE spf_headers)
add_test(NAME dsp.fir_tail COMMAND fir_filter_test)

add_executable(tee_test tee_test.cpp)
target_link_libraries(tee_test PRIVATE spf_headers)
add_test(NAME stream.tee COMMAND tee_test)

add_executable(window_test window_test.cpp)
target_link_libraries(window_test PRIVATE spf_headers)
add_test(NAME filter.windows COMMAND window_test)

add_executable(lowpass_design_test lowpass_design_test.cpp)
target_link_libraries(lowpass_design_test PRIVATE spf_headers)
add_test(NAME filter.lowpass COMMAND lowpass_design_test)

add_executable(add_test add_test.cpp)
target_link_libraries(add_test PRIVATE spf_headers)
add_test(NAME math.add COMMAND add_test)

add_executable(file_sink_test file_sink_test.cpp)
target_link_libraries(file_sink_test PRIVATE spf_headers)
add_test(NAME io.file_sink COMMAND file_sink_test)

add_executable(file_source_test file_source_test.cpp)
target_link_libraries(file_source_test PRIVATE spf_headers)
add_test(NAME io.file_source COMMAND file_source_test)
