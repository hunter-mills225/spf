#include "spf/core/flow_graph.hpp"
#include "spf/core/types/sample_types.hpp"
#include "spf/dsp/fft.hpp"
#include "spf/sink/vector_sink.hpp"
#include "spf/source/sin_generator.hpp"

#include <array>
#include <complex>
#include <cstddef>
#include <iostream>
#include <memory>
#include <numbers>
#include <span>
#include <type_traits>
#include <utility>
#include <vector>

namespace {

    using spf::FlowStatus;
    using spf::complex64;
    using spf::complex128;
    using spf::float32;

    template <typename T, typename U>
    concept HasFftBlock = requires { typename spf::Fft<T, U>; };

    static_assert(HasFftBlock<float32, complex64>);
    static_assert(HasFftBlock<float32, complex128>);
    static_assert(!HasFftBlock<float32, float32>);
    static_assert(!HasFftBlock<float32, std::complex<long double>>);
    static_assert(!HasFftBlock<bool, complex128>);

    template <typename U>
    constexpr double tolerance = std::is_same_v<U, complex64> ? 1e-6 : 1e-12;

    template <typename FftBlock, typename U>
    int test_float_flowgraph() {
        constexpr std::size_t fft_size = 8;
        constexpr std::size_t input_count = fft_size + 2;
        constexpr std::size_t output_count = 2 * fft_size;
        spf::FlowGraph graph;
        std::unique_ptr<spf::VectorSink<U>> sink = std::make_unique<spf::VectorSink<U>>("sink");
        spf::VectorSink<U>* captured = sink.get();

        // A zero-frequency cosine gives one full frame of ones, then two more ones.
        if (graph.add_block(std::make_unique<spf::SinGenerator<float32>>(
                "source", 8.0f, 0.0f, 1.0f, 0.0f, input_count)) != FlowStatus::Success ||
            graph.add_block(std::make_unique<FftBlock>("fft", fft_size)) != FlowStatus::Success ||
            graph.add_block(std::move(sink)) != FlowStatus::Success ||
            graph.add_connection<float32>("source", 0, "fft", 0) != FlowStatus::Success ||
            graph.add_connection<U>("fft", 0, "sink", 0) != FlowStatus::Success) {
            std::cerr << "Could not wire the FFT flowgraph\n";
            return 1;
        }

        const spf::ProcessResult result = graph.run();
        if (result.status != spf::ProcessStatus::Success ||
            result.consumed != input_count + output_count ||
            result.produced != input_count + output_count) {
            std::cerr << "Expected a completed graph with two full output frames\n";
            return 1;
        }

        const std::vector<U> spectrum = captured->get_vector();
        if (spectrum.size() != output_count) {
            std::cerr << "Expected " << output_count << " bins, got " << spectrum.size() << '\n';
            return 1;
        }

        for (std::size_t bin = 0; bin < fft_size; ++bin) {
            const complex128 full_expected = bin == 0 ? complex128{fft_size, 0.0} : complex128{};
            if (!(std::abs(static_cast<complex128>(spectrum[bin]) - full_expected) <= tolerance<U>)) {
                std::cerr << "Full frame mismatch at bin " << bin << '\n';
                return 1;
            }

            // The padded frame is [1, 1, 0, ...], so only positions 0 and 1 contribute.
            const double angle = -2.0 * std::numbers::pi * bin / fft_size;
            const complex128 padded_expected = 1.0 + std::polar(1.0, angle);
            if (!(std::abs(static_cast<complex128>(spectrum[fft_size + bin]) - padded_expected) <= tolerance<U>)) {
                std::cerr << "Padded frame mismatch at bin " << bin << '\n';
                return 1;
            }
        }
        return 0;
    }

    template <typename T, typename U>
    int test_input_conversion(T sample, complex128 expected_sample) {
        constexpr std::size_t fft_size = 4;
        spf::Fft<T, U> fft("fft", fft_size);

        // Split the views at different offsets. The only nonzero input is at index 1.
        const std::array<T, 1> input_first{};
        const std::array<T, 3> input_second{sample, T{}, T{}};
        std::array<U, 2> output_first{};
        std::array<U, 2> output_second{};
        const spf::InputView input{spf::sample_format_v<T>, input_first.data(), input_first.size(),
                                  input_second.data(), input_second.size()};
        const spf::OutputView output{spf::sample_format_v<U>, output_first.data(), output_first.size(),
                                    output_second.data(), output_second.size()};

        const spf::ProcessResult result = fft.process(std::span(&input, 1), std::span(&output, 1));
        if (result.status != spf::ProcessStatus::Success ||
            result.consumed != fft_size || result.produced != fft_size) {
            std::cerr << "FFT failed to process split views\n";
            return 1;
        }

        const spf::BufferView<U> spectrum = spf::cast_output_view<U>(output);
        const std::array<complex128, fft_size> phasors{{{1.0, 0.0}, {0.0, -1.0},
                                                      {-1.0, 0.0}, {0.0, 1.0}}};
        for (std::size_t bin = 0; bin < fft_size; ++bin) {
            const complex128 expected = expected_sample * phasors[bin];
            if (!(std::abs(static_cast<complex128>(spectrum[bin]) - expected) <= tolerance<U>)) {
                std::cerr << "FFT conversion from " << spf::to_string(spf::sample_format_v<T>)
                          << " to " << spf::to_string(spf::sample_format_v<U>)
                          << " failed at bin " << bin << '\n';
                return 1;
            }
        }
        return 0;
    }

} // namespace

int main() {
    return test_float_flowgraph<spf::Fft<float32>, complex128>() ||
           test_float_flowgraph<spf::Fft<float32, complex64>, complex64>() ||
           test_input_conversion<spf::float64, complex64>(1.25, {1.25, 0.0}) ||
           test_input_conversion<spf::int16, complex64>(-3, {-3.0, 0.0}) ||
           test_input_conversion<spf::uint32, complex128>(5, {5.0, 0.0}) ||
           test_input_conversion<complex64, complex128>({1.25f, -0.75f}, {1.25, -0.75}) ||
           test_input_conversion<complex128, complex64>({-1.75, 0.5}, {-1.75, 0.5});
}
