#include "spf/dsp/gain.hpp"

#include <cstddef>
#include <iostream>

int main() {
    using spf::float32;
    using spf::SampleFormat;

    constexpr float32 scale = -0.5f;
    spf::Gain<float32> gain("gain", scale);
    const std::size_t count = gain.input_port(0).get_batch_size();
    spf::OutputPort source(SampleFormat::float32, "source", count);
    spf::InputPort sink(SampleFormat::float32, "sink", count);
    spf::Connection<float32> input(gain.input_port(0), source);
    spf::Connection<float32> output(sink, gain.output_port(0));

    if (gain.plan_work().status != spf::WorkStatus::Waiting) {
        std::cerr << "Gain should wait for input\n";
        return 1;
    }

    const auto source_view = source.reserve_output_view(count);
    if (!source_view) {
        std::cerr << "Could not reserve one input batch\n";
        return 1;
    }
    const auto write = spf::cast_output_view<float32>(*source_view);
    if (write.size() != count) {
        std::cerr << "Input reservation did not contain a full batch\n";
        return 1;
    }
    for (std::size_t i = 0; i < count; ++i) {
        write[i] = static_cast<float32>(i + 1);
    }
    source.write_commit();

    const auto request = gain.plan_work();
    if (request.status != spf::WorkStatus::Ready || request.input_count != count || request.output_count != count) {
        std::cerr << "Gain should be ready after one input batch is committed\n";
        return 1;
    }

    auto& gain_input = gain.input_port(0);
    auto& gain_output = gain.output_port(0);
    const auto input_view = gain_input.reserve_input_view(request.input_count);
    const auto output_view = gain_output.reserve_output_view(request.output_count);
    if (!input_view || !output_view) {
        std::cerr << "Could not reserve both views for Gain\n";
        return 1;
    }

    const spf::InputView inputs[]{*input_view};
    const spf::OutputView outputs[]{*output_view};
    const auto result = gain.process(inputs, outputs);
    if (result.status != spf::ProcessStatus::Success || result.consumed != count || result.produced != count) {
        std::cerr << "Gain should consume and produce one batch\n";
        return 1;
    }
    gain_output.write_commit();
    gain_input.read_release();

    const auto sink_view = sink.reserve_input_view(count);
    if (!sink_view) {
        std::cerr << "Could not read one output batch\n";
        return 1;
    }
    const auto read = spf::cast_input_view<float32>(*sink_view);
    if (read.size() != count) {
        std::cerr << "Output reservation did not contain a full batch\n";
        return 1;
    }
    for (std::size_t i = 0; i < count; ++i) {
        const float32 expected = static_cast<float32>(i + 1) * scale;
        if (read[i] != expected) {
            std::cerr << "Sample " << i << ": expected " << expected << ", got " << read[i] << '\n';
            return 1;
        }
    }
    sink.read_release();

    if (gain.plan_work().status != spf::WorkStatus::Waiting || output.get_buffer_level() != 0) {
        std::cerr << "Gain should be waiting for input with its output drained\n";
        return 1;
    }
}
