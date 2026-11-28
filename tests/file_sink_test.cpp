#include <cmath>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <numbers>
#include <random>
#include <stdexcept>
#include <string>
#include <system_error>
#include <vector>
#include "spf/core/flow_graph.hpp"
#include "spf/dsp/fir_filter.hpp"
#include "spf/sink/file_sink.hpp"
#include "spf/source/sin_generator.hpp"

namespace {

    struct TempDirectory {
        std::filesystem::path path = std::filesystem::temp_directory_path() /
            ("spf-file-sink-" + std::to_string(std::random_device{}()));

        TempDirectory() {
            if (!std::filesystem::create_directory(path)) {
                throw std::runtime_error("Could not create a temporary capture directory");
            }
        }

        ~TempDirectory() {
            std::error_code error;
            std::filesystem::remove_all(path, error);
        }
    };

    bool check_capture(const std::filesystem::path& path) {
        using Sample = spf::float64;
        using spf::FlowStatus;
        constexpr float fs = 8192.0f;
        constexpr float frequency = 512.0f;
        constexpr std::size_t input_count = 2051;
        constexpr std::size_t output_count = input_count + 2;

        spf::FlowGraph graph;
        // This FIR leaves the input waveform unchanged and appends two zeros.
        // Its three-sample batches force a split write at the 2048-slot ring boundary.
        if (graph.add_block(std::make_unique<spf::SinGenerator<Sample>>(
                "source", fs, frequency, 1.0f, 0.0f, input_count)) != FlowStatus::Success ||
            graph.add_block(std::make_unique<spf::FirFilter<Sample>>(
                "fir", std::vector<Sample>{1.0, 0.0, 0.0})) != FlowStatus::Success ||
            graph.add_block(std::make_unique<spf::FileSink<Sample>>("capture", path.string())) != FlowStatus::Success ||
            graph.add_connection<Sample>("source", 0, "fir", 0) != FlowStatus::Success ||
            graph.add_connection<Sample>("fir", 0, "capture", 0) != FlowStatus::Success ||
            graph.run().status != spf::ProcessStatus::Success) {
            std::cerr << "Could not complete the capture flowgraph\n";
            return false;
        }

        // The graph still owns the sink here, so the capture must already be flushed.
        std::ifstream capture(path, std::ios::binary);
        for (std::size_t i = 0; i < output_count; ++i) {
            Sample actual{};
            if (!capture.read(reinterpret_cast<char*>(&actual), sizeof(actual))) {
                std::cerr << "Capture ended at sample " << i << '\n';
                return false;
            }
            const Sample expected = i < input_count
                ? std::cos(2.0 * std::numbers::pi * frequency * static_cast<double>(i) / fs)
                : 0.0;
            if (!(std::abs(actual - expected) <= 1e-12)) {
                std::cerr << "Capture differs at sample " << i << '\n';
                return false;
            }
        }

        if (capture.peek() != std::char_traits<char>::eof() || capture.bad()) {
            std::cerr << "Expected exactly " << output_count << " samples in the capture\n";
            return false;
        }
        return true;
    }

} // namespace

int main() {
    try {
        const TempDirectory temp;
        return check_capture(temp.path / "capture.bin") ? 0 : 1;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
