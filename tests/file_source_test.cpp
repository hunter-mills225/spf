#include <algorithm>
#include <array>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <random>
#include <span>
#include <stdexcept>
#include <string>
#include <system_error>
#include <utility>
#include "spf/core/flow_graph.hpp"
#include "spf/source/file_source.hpp"
#include "spf/sink/vector_sink.hpp"

namespace {

    using Sample = spf::float32;

    struct TempDirectory {
        std::filesystem::path path = std::filesystem::temp_directory_path() /
            ("spf-file-source-" + std::to_string(std::random_device{}()));

        TempDirectory() {
            if (!std::filesystem::create_directory(path)) {
                throw std::runtime_error("Could not create a temporary fixture directory");
            }
        }

        ~TempDirectory() {
            std::error_code error;
            std::filesystem::remove_all(path, error);
        }
    };

    void write_samples(const std::filesystem::path& path, std::span<const Sample> samples) {
        std::ofstream file(path, std::ios::binary);
        if (!samples.empty()) {
            file.write(reinterpret_cast<const char*>(samples.data()),
                       static_cast<std::streamsize>(samples.size_bytes()));
        }
        file.close();
        if (!file) {
            throw std::runtime_error("Could not write fixture " + path.string());
        }
    }

    bool check_readback(const std::filesystem::path& path, std::span<const Sample> expected) {
        using spf::FlowStatus;
        write_samples(path, expected);

        spf::FlowGraph graph;
        auto sink = std::make_unique<spf::VectorSink<Sample>>("sink");
        auto* captured = sink.get();
        if (graph.add_block(std::make_unique<spf::FileSource<Sample>>("source", path.string())) != FlowStatus::Success ||
            graph.add_block(std::move(sink)) != FlowStatus::Success ||
            graph.add_connection<Sample>("source", 0, "sink", 0) != FlowStatus::Success) {
            std::cerr << "Could not wire the FileSource flowgraph\n";
            return false;
        }

        const auto result = graph.run();
        if (result.status != spf::ProcessStatus::Success || result.produced != expected.size() ||
            result.consumed != expected.size() || !std::ranges::equal(captured->get_vector(), expected)) {
            std::cerr << "Expected " << expected.size() << " samples in file order from " << path << '\n';
            return false;
        }
        return true;
    }

    bool check_partial_sample(const std::filesystem::path& path) {
        write_samples(path, {});
        std::filesystem::resize_file(path, 1);
        try {
            spf::FileSource<Sample> source("partial", path.string());
        } catch (const std::invalid_argument&) {
            return true;
        }
        std::cerr << "Expected FileSource to reject a partial sample\n";
        return false;
    }

    bool check_short_read(const std::filesystem::path& path) {
        const std::array<Sample, 2> samples{1.5f, -2.0f};
        write_samples(path, samples);
        spf::FileSource<Sample> source("truncated", path.string());
        std::filesystem::resize_file(path, sizeof(Sample));

        // The file shrank after construction, while the reservation still expects two samples.
        std::array<Sample, 2> output{};
        const std::array views{spf::OutputView{spf::sample_format_v<Sample>, &output[0], 1, &output[1], 1}};
        const auto result = source.process({}, views);
        if (result.status != spf::ProcessStatus::Error || result.produced != 0) {
            std::cerr << "Expected a short read to fail the entire output batch\n";
            return false;
        }
        return true;
    }

} // namespace

int main() {
    try {
        const TempDirectory temp;
        // Cross the ring capacity and finish with a partial 32-sample batch.
        std::array<Sample, 2051> samples{};
        for (std::size_t i = 0; i < samples.size(); ++i) {
            samples[i] = static_cast<Sample>(i) * 0.25f - 7.5f;
        }

        const bool readback = check_readback(temp.path / "samples.bin", samples);
        const bool empty = check_readback(temp.path / "empty.bin", {});
        const bool partial = check_partial_sample(temp.path / "partial.bin");
        const bool short_read = check_short_read(temp.path / "truncated.bin");
        return readback && empty && partial && short_read ? 0 : 1;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
