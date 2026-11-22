find_package(Threads REQUIRED)

add_executable(ring_buffer_test ring_buffer_test.cpp)
target_include_directories(ring_buffer_test PRIVATE ${PROJECT_SOURCE_DIR}/include)
target_link_libraries(ring_buffer_test PRIVATE Threads::Threads)

foreach(test_case IN ITEMS capacity empty_and_full reservations wraparound spsc_fifo)
    add_test(NAME ring_buffer.${test_case} COMMAND ring_buffer_test ${test_case})
endforeach()

# A broken producer or consumer can leave the other waiting for progress.
set_tests_properties(ring_buffer.spsc_fifo PROPERTIES TIMEOUT 10)

foreach(test_case IN ITEMS sample_formats sample_type_traits block_ports single_connection flow_graph_simple)
    add_executable(${test_case}_test ${test_case}_test.cpp)
    target_include_directories(${test_case}_test PRIVATE ${PROJECT_SOURCE_DIR}/include)
    add_test(NAME core.${test_case} COMMAND ${test_case}_test)
endforeach()

add_executable(gain_test gain_test.cpp)
target_include_directories(gain_test PRIVATE ${PROJECT_SOURCE_DIR}/include)
add_test(NAME dsp.gain COMMAND gain_test)

add_executable(fir_filter_test fir_filter_test.cpp)
target_include_directories(fir_filter_test PRIVATE ${PROJECT_SOURCE_DIR}/include)
add_test(NAME dsp.fir_tail COMMAND fir_filter_test)

add_executable(tee_test tee_test.cpp)
target_include_directories(tee_test PRIVATE ${PROJECT_SOURCE_DIR}/include)
add_test(NAME stream.tee COMMAND tee_test)
