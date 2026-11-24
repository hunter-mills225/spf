#include <algorithm>
#include <cstddef>
#include <iostream>
#include <memory>
#include <utility>
#include "spf/core/flow_graph.hpp"
#include "spf/math/add.hpp"
#include "spf/stream/sin_generator.hpp"
#include "spf/stream/vector_sink.hpp"

namespace {

    bool check_add(std::size_t first_count, std::size_t second_count) {
        using Sample = spf::float32;
        using spf::FlowStatus;

        spf::FlowGraph graph;
        auto sink = std::make_unique<spf::VectorSink<Sample>>("sink");
        auto* captured = sink.get();

        // Run Add between the sources so it sees an initially empty live input.
        if (graph.add_block(std::make_unique<spf::SinGenerator<Sample>>(
                "first", 1024.0f, 0.0f, 1.0f, 0.0f, first_count)) != FlowStatus::Success ||
            graph.add_block(std::make_unique<spf::Add<Sample>>("add", 2)) != FlowStatus::Success ||
            graph.add_block(std::make_unique<spf::SinGenerator<Sample>>(
                "second", 1024.0f, 0.0f, 2.0f, 0.0f, second_count)) != FlowStatus::Success ||
            graph.add_block(std::move(sink)) != FlowStatus::Success ||
            graph.add_connection<Sample>("first", 0, "add", 0) != FlowStatus::Success ||
            graph.add_connection<Sample>("second", 0, "add", 1) != FlowStatus::Success ||
            graph.add_connection<Sample>("add", 0, "sink", 0) != FlowStatus::Success) {
            std::cerr << "Could not wire the Add flowgraph\n";
            return false;
        }

        const auto result = graph.run();
        const auto samples = captured->get_vector();
        if (result.status != spf::ProcessStatus::Success ||
            samples.size() != std::max(first_count, second_count)) {
            std::cerr << "Expected Add to finish and produce " << std::max(first_count, second_count)
                      << " samples, got " << samples.size() << '\n';
            return false;
        }

        for (std::size_t i = 0; i < samples.size(); ++i) {
            const Sample expected = (i < first_count ? 1.0f : 0.0f) + (i < second_count ? 2.0f : 0.0f);
            if (samples[i] != expected) {
                std::cerr << "Sample " << i << " should be " << expected << ", got " << samples[i] << '\n';
                return false;
            }
        }
        return true;
    }

} // namespace

int main() {
    return check_add(37, 37) && check_add(37, 151) && check_add(151, 37) && check_add(0, 0) ? 0 : 1;
}
