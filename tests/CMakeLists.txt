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

add_executable(nco_test nco_test.cpp)
target_link_libraries(nco_test PRIVATE spf_headers)

foreach(test_case IN ITEMS
    real_tone
    complex_tone
    negative_frequency
    zero_frequency
    amplitude
    initial_phase
    linear_chirp
    negative_chirp
    clear
    reconfiguration
    batch_continuity
    empty_batch
)
    add_test(NAME dsp.nco.${test_case}
             COMMAND nco_test ${test_case})
endforeach()

add_executable(fir_primitive_test fir_primitive_test.cpp)
target_link_libraries(fir_primitive_test PRIVATE spf_headers)

foreach(test_case IN ITEMS
    impulse
    step
    convolution
    single_tap
    batch_continuity
    circular_wrap
    complex
    drain
    partial_drain
    empty_drain
    reset
    set_taps
    empty_input
    invalid_taps
    output_capacity
)
    add_test(
        NAME dsp.fir.${test_case}
        COMMAND fir_primitive_test ${test_case}
    )
endforeach()

add_executable(gaussian_test gaussian_test.cpp)
target_link_libraries(gaussian_test PRIVATE spf_headers)

foreach(test_case IN ITEMS
    real_mean
    real_variance
    complex_mean
    complex_variance
    complex_independence
    seed_reproducibility
    different_seeds
    reseed
    reset
    set_params
    complex_set_params
    batch_continuity
    span_output
    empty_batch
    invalid_variance
    invalid_mean
    gaussian_distribution
)
    add_test(NAME dsp.gaussian.${test_case} COMMAND gaussian_test ${test_case})
endforeach()

add_executable(fft_test fft_test.cpp)
target_link_libraries(fft_test PRIVATE spf_headers)
add_test(NAME dsp.fft COMMAND fft_test)

add_executable(fft_block_test fft_block_test.cpp)
target_link_libraries(fft_block_test PRIVATE spf_headers)
add_test(NAME dsp.fft_block COMMAND fft_block_test)
