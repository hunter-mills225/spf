#include "spf/core/flow_graph.hpp"
#include "spf/core/plot_viewer.hpp"
#include "spf/dsp/downsampling_fir.hpp"
#include "spf/math/add.hpp"
#include "spf/sink/freq_sink.hpp"
#include "spf/source/gaussian_noise.hpp"
#include "spf/source/sin_generator.hpp"
#include "spf/stream/tee.hpp"
#include "spf/stream/throttle.hpp"

#include <atomic>
#include <cstddef>
#include <exception>
#include <future>
#include <iostream>
#include <memory>
#include <utility>

int main() {
    using Sample = spf::float32;
    using spf::FlowStatus;

    constexpr float input_rate = 48'000.0f;
    constexpr std::size_t decimation = 3;
    constexpr float output_rate = input_rate / decimation;
    constexpr float tone = 3'000.0f;
    constexpr float noise_variance = 0.04f;
    constexpr std::size_t fft_size = 1024;
    constexpr auto before_name = "Before decimation (48 kS/s)";
    constexpr auto after_name = "After decimation (16 kS/s)";

    try {
        spf::FlowGraph graph;
        spf::PlotViewer viewer;
        auto before = std::make_unique<spf::FreqPlot<Sample>>(before_name, input_rate, fft_size);
        auto after = std::make_unique<spf::FreqPlot<Sample>>(after_name, output_rate, fft_size);
        auto* before_plot = before.get();
        auto* after_plot = after.get();

        // Add noise before the split so both branches see the same noisy tone.
        if (graph.add_block(std::make_unique<spf::SinGenerator<Sample>>(
                "source", input_rate, tone, 1.0f, 0.0f)) != FlowStatus::Success ||
            graph.add_block(std::make_unique<spf::GaussianNoise<Sample>>(
                "noise", 0.0f, noise_variance)) != FlowStatus::Success ||
            graph.add_block(std::make_unique<spf::Add<Sample>>("sum", 2)) != FlowStatus::Success ||
            graph.add_block(std::make_unique<spf::Throttle<Sample>>("throttle", input_rate)) != FlowStatus::Success ||
            graph.add_block(std::make_unique<spf::Tee<Sample>>("split", 2)) != FlowStatus::Success ||
            graph.add_block(std::move(before)) != FlowStatus::Success ||
            graph.add_block(std::make_unique<spf::DownsamplingFir<Sample>>(
                "decimator", input_rate, decimation)) != FlowStatus::Success ||
            graph.add_block(std::move(after)) != FlowStatus::Success ||
            graph.add_connection<Sample>("source", 0, "sum", 0) != FlowStatus::Success ||
            graph.add_connection<Sample>("noise", 0, "sum", 1) != FlowStatus::Success ||
            graph.add_connection<Sample>("sum", 0, "throttle", 0) != FlowStatus::Success ||
            graph.add_connection<Sample>("throttle", 0, "split", 0) != FlowStatus::Success ||
            graph.add_connection<Sample>("split", 0, before_name, 0) != FlowStatus::Success ||
            graph.add_connection<Sample>("split", 1, "decimator", 0) != FlowStatus::Success ||
            graph.add_connection<Sample>("decimator", 0, after_name, 0) != FlowStatus::Success) {
            std::cerr << "Could not wire the decimation example\n";
            return 1;
        }

        viewer.register_freq_plot(*before_plot);
        viewer.register_freq_plot(*after_plot);

        std::atomic<bool> stop_requested{false};
        auto dsp = std::async(std::launch::async, [&] {
            return graph.run(&stop_requested);
        });
        try {
            viewer.run();
        } catch (...) {
            stop_requested.store(true, std::memory_order_relaxed);
            throw;
        }
        stop_requested.store(true, std::memory_order_relaxed);
        if (dsp.get().status != spf::ProcessStatus::Success) {
            std::cerr << "The decimation flowgraph did not complete successfully\n";
            return 1;
        }
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
