#include "spf/core/flow_graph.hpp"
#include "spf/dsp/gain.hpp"
#include "spf/stream/sin_generator.hpp"
#include "spf/stream/vector_sink.hpp"

#include <iostream>
#include <memory>

int main() {
    using Sample = spf::float32;
    using spf::FlowStatus;

    spf::FlowGraph graph;
    if (graph.add_block(std::make_unique<spf::SinGenerator<Sample>>(
            "source", 32000.0f, 4000.0f, 1.0f, 0.0f, 2051)) != FlowStatus::Success ||
        graph.add_block(std::make_unique<spf::Gain<Sample>>("gain", -0.5f)) != FlowStatus::Success ||
        graph.add_block(std::make_unique<spf::VectorSink<Sample>>("sink")) != FlowStatus::Success ||
        graph.add_connection<Sample>("source", 0, "gain", 0) != FlowStatus::Success ||
        graph.add_connection<Sample>("gain", 0, "sink", 0) != FlowStatus::Success) {
        return 1;
    }

    if (graph.run().status != spf::ProcessStatus::Success) {
        return 1;
    }

    auto* sink = dynamic_cast<spf::VectorSink<Sample>*>(graph.get_block("sink"));
    if (!sink) {
        return 1;
    }
    const auto samples = sink->get_vector();
    std::cout << "Captured " << samples.size() << " samples\n";
}
