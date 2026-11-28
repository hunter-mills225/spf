#include "spf/core/flow_graph.hpp"
#include "spf/core/plot_viewer.hpp"
#include "spf/sink/time_sink.hpp"
#include "spf/source/sin_generator.hpp"
#include "spf/stream/throttle.hpp"

#include <array>
#include <atomic>
#include <cstddef>
#include <exception>
#include <future>
#include <iostream>
#include <memory>
#include <string>
#include <utility>

namespace {

    using Sample = spf::float32;
    constexpr float sample_rate = 1000.0f;

} // namespace

int main() {
    using spf::FlowStatus;

    constexpr std::array frequencies_hz{1, 2};
    constexpr auto history_size = static_cast<std::size_t>(sample_rate); // One second.

    try {
        spf::FlowGraph graph;
        spf::PlotViewer viewer;

        for (const int frequency_hz : frequencies_hz) {
            const std::string label = std::to_string(frequency_hz) + " Hz";
            const std::string source_name = "source " + label;
            const std::string throttle_name = "throttle " + label;
            const std::string sink_name = "plot " + label;
            auto sink = std::make_unique<spf::TimePlot<Sample>>(sink_name, history_size);
            auto* plot = sink.get();

            if (graph.add_block(std::make_unique<spf::SinGenerator<Sample>>(
                    source_name, sample_rate, static_cast<float>(frequency_hz), 1.0f, 0.0f)) != FlowStatus::Success ||
                graph.add_block(std::make_unique<spf::Throttle<Sample>>(throttle_name, sample_rate)) !=
                    FlowStatus::Success ||
                graph.add_block(std::move(sink)) != FlowStatus::Success ||
                graph.add_connection<Sample>(source_name, 0, throttle_name, 0) != FlowStatus::Success ||
                graph.add_connection<Sample>(throttle_name, 0, sink_name, 0) != FlowStatus::Success) {
                std::cerr << "Could not wire the " << label << " plot\n";
                return 1;
            }

            // The graph owns the sink. The viewer reads its snapshots while the graph lives.
            viewer.register_time_plot(*plot, /*scroll=*/true);
        }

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
            std::cerr << "The plot flowgraph did not complete successfully\n";
            return 1;
        }
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
