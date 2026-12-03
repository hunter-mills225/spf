#include "spf/core/flow_graph.hpp"
#include "spf/core/types/sample_types.hpp"
#include "spf/dsp/fft.hpp"
#include "spf/sink/vector_sink.hpp"
#include "spf/source/sin_generator.hpp"

#include <complex>
#include <cstddef>
#include <iostream>
#include <memory>
#include <numbers>
#include <utility>

int main() {
    using spf::FlowStatus;
    using spf::complex128;
    using spf::float32;

    constexpr std::size_t fft_size = 8;
    constexpr std::size_t input_count = fft_size + 2;
    constexpr std::size_t output_count = 2 * fft_size;
    spf::FlowGraph graph;
    auto sink = std::make_unique<spf::VectorSink<complex128>>("sink");
    auto* captured = sink.get();

    // A zero-frequency cosine gives one full frame of ones, then two more ones.
    if (graph.add_block(std::make_unique<spf::SinGenerator<float32>>(
            "source", 8.0f, 0.0f, 1.0f, 0.0f, input_count)) != FlowStatus::Success ||
        graph.add_block(std::make_unique<spf::Fft<float32>>("fft", fft_size)) != FlowStatus::Success ||
        graph.add_block(std::move(sink)) != FlowStatus::Success ||
        graph.add_connection<float32>("source", 0, "fft", 0) != FlowStatus::Success ||
        graph.add_connection<complex128>("fft", 0, "sink", 0) != FlowStatus::Success) {
        std::cerr << "Could not wire the FFT flowgraph\n";
        return 1;
    }

    const auto result = graph.run();
    if (result.status != spf::ProcessStatus::Success ||
        result.consumed != input_count + output_count ||
        result.produced != input_count + output_count) {
        std::cerr << "Expected a completed graph with two full output frames\n";
        return 1;
    }

    const auto spectrum = captured->get_vector();
    if (spectrum.size() != output_count) {
        std::cerr << "Expected " << output_count << " bins, got " << spectrum.size() << '\n';
        return 1;
    }

    constexpr double tolerance = 1e-12;
    for (std::size_t bin = 0; bin < fft_size; ++bin) {
        const complex128 full_expected = bin == 0 ? complex128{fft_size, 0.0} : complex128{};
        if (!(std::abs(spectrum[bin] - full_expected) <= tolerance)) {
            std::cerr << "Full frame mismatch at bin " << bin << '\n';
            return 1;
        }

        // The padded frame is [1, 1, 0, ...], so only positions 0 and 1 contribute.
        const double angle = -2.0 * std::numbers::pi * bin / fft_size;
        const complex128 padded_expected = 1.0 + std::polar(1.0, angle);
        if (!(std::abs(spectrum[fft_size + bin] - padded_expected) <= tolerance)) {
            std::cerr << "Padded frame mismatch at bin " << bin << '\n';
            return 1;
        }
    }
}
