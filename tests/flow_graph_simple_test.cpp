#include "spf/core/flow_graph.hpp"
#include "spf/core/types/sample_types.hpp"
#include "spf/dsp/gain.hpp"
#include "spf/stream/sin_generator.hpp"
#include "spf/stream/vector_sink.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <iostream>
#include <memory>
#include <numbers>

int main() {
    constexpr std::size_t sample_count = 2051;
    constexpr float sample_rate = 32000.0f;
    constexpr float frequency = 4000.0f;
    constexpr float amplitude = 0.75f;
    constexpr float phase = std::numbers::pi_v<float> / 2.0f;
    constexpr float gain = -0.5f;

    spf::FlowGraph flow;

    if (flow.add_block(std::make_unique<spf::SinGenerator<spf::float32>>(
            "sin_gen", sample_rate, frequency, amplitude, phase, sample_count)) != spf::FlowStatus::Success) {
        std::cerr << "Could not add the sine generator\n";
        return 1;
    }
    if (flow.add_block(std::make_unique<spf::Gain<spf::float32>>("gain", gain)) != spf::FlowStatus::Success) {
        std::cerr << "Could not add the gain block\n";
        return 1;
    }
    if (flow.add_block(std::make_unique<spf::VectorSink<spf::float32>>("vec_sink")) != spf::FlowStatus::Success) {
        std::cerr << "Could not add the vector sink\n";
        return 1;
    }

    if (flow.add_connection<spf::float32>("sin_gen", 0, "gain", 0) != spf::FlowStatus::Success) {
        std::cerr << "Could not connect sin_gen to gain\n";
        return 1;
    }
    if (flow.add_connection<spf::float32>("gain", 0, "vec_sink", 0) != spf::FlowStatus::Success) {
        std::cerr << "Could not connect gain to vec_sink\n";
        return 1;
    }

    const auto result = flow.run();
    if (result.status != spf::ProcessStatus::Success) {
        std::cerr << "Flow graph returned status " << static_cast<int>(result.status)
                  << " after producing " << result.produced << " and consuming " << result.consumed
                  << " samples\n";
        return 1;
    }

    auto* sink = dynamic_cast<spf::VectorSink<spf::float32>*>(flow.get_block("vec_sink"));
    if (sink == nullptr) {
        std::cerr << "vec_sink is missing or has the wrong type\n";
        return 1;
    }

    const auto& samples = sink->get_vector();
    if (samples.size() != sample_count) {
        std::cerr << "Expected " << sample_count << " samples in vec_sink, got " << samples.size() << '\n';
        return 1;
    }

    // At 4 kHz and 32 kS/s, a cosine starting at pi/2 repeats every eight samples.
    constexpr float scaled_amplitude = amplitude * gain;
    constexpr float diagonal = scaled_amplitude * std::numbers::sqrt2_v<float> / 2.0f;
    constexpr std::array expected_cycle{0.0f, -diagonal, -scaled_amplitude, -diagonal,
                                        0.0f, diagonal, scaled_amplitude, diagonal};
    constexpr float tolerance = 1e-5f;
    for (std::size_t i = 0; i < samples.size(); ++i) {
        const float expected = expected_cycle[i % expected_cycle.size()];
        if (!(std::abs(samples[i] - expected) <= tolerance)) {
            std::cerr << "Sample " << i << ": expected " << expected << ", got " << samples[i] << '\n';
            return 1;
        }
    }

    return 0;
}
