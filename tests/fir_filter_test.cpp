#include "spf/core/flow_graph.hpp"
#include "spf/dsp/fir_filter.hpp"
#include "spf/stream/sin_generator.hpp"
#include "spf/stream/vector_sink.hpp"

#include <iostream>
#include <memory>
#include <utility>
#include <vector>

int main() {
    using spf::FlowStatus;
    using spf::float32;

    spf::FlowGraph graph;
    auto sink = std::make_unique<spf::VectorSink<float32>>("sink");
    auto* captured = sink.get();

    // Zero frequency gives four ones. The last two outputs come from the FIR tail.
    const std::vector<float32> expected{1.0f, 3.0f, 6.0f, 6.0f, 5.0f, 3.0f};
    if (graph.add_block(std::make_unique<spf::SinGenerator<float32>>(
            "source", 8.0f, 0.0f, 1.0f, 0.0f, 4)) != FlowStatus::Success ||
        graph.add_block(std::make_unique<spf::FirFilter<float32>>(
            "fir", std::vector<float32>{1.0f, 2.0f, 3.0f})) != FlowStatus::Success ||
        graph.add_block(std::move(sink)) != FlowStatus::Success ||
        graph.add_connection<float32>("source", 0, "fir", 0) != FlowStatus::Success ||
        graph.add_connection<float32>("fir", 0, "sink", 0) != FlowStatus::Success) {
        std::cerr << "Could not wire the FIR flowgraph\n";
        return 1;
    }

    const auto result = graph.run();
    if (result.status != spf::ProcessStatus::Success || result.consumed != 4 + expected.size() ||
        result.produced != 4 + expected.size()) {
        std::cerr << "Expected two output-only tail samples and a completed graph\n";
        return 1;
    }

    if (captured->get_vector() != expected) {
        std::cerr << "FIR output should contain the entire convolution, including the tail\n";
        return 1;
    }
}
