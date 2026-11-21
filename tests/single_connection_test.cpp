#include "spf/core/block.hpp"
#include "spf/core/connection.hpp"

#include <cstddef>
#include <iostream>
#include <stdexcept>

namespace {

using spf::float32;
using spf::ProcessStatus;
using spf::SampleFormat;

constexpr std::size_t batch_size = 16;

void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

template <typename Exception, typename Operation>
void check_throws(Operation operation, const char* message) {
    try {
        operation();
    } catch (const Exception&) {
        return;
    }
    throw std::runtime_error(message);
}

class StartBlock final : public spf::Block {
public:
    StartBlock() : Block({}, {spf::OutputPort(SampleFormat::float32, "start", batch_size)}, "start") {}

    bool is_ready() override { return true; }

    spf::ProcessResult process() override {
        auto& port = output_port(0);
        auto view = port.write_reserve<float32>(batch_size);
        if (!view.valid) {
            return {ProcessStatus::InsufficientOutputSpace, 0, 0};
        }

        const auto count = view.size();
        for (std::size_t i = 0; i < count; ++i) {
            view[i] = static_cast<float32>(i);
        }
        port.write_commit<float32>();
        return {ProcessStatus::Success, 0, count};
    }
};

class EndBlock final : public spf::Block {
public:
    EndBlock() : Block({spf::InputPort(SampleFormat::float32, "end", batch_size)}, {}, "end") {}

    bool is_ready() override { return true; }

    spf::ProcessResult process() override {
        auto& port = input_port(0);
        auto view = port.read_buf<float32>(batch_size);
        if (!view.valid) {
            return {ProcessStatus::InsufficientInput, 0, 0};
        }

        const auto count = view.size();
        auto status = ProcessStatus::Success;
        for (std::size_t i = 0; i < count; ++i) {
            if (view[i] != static_cast<float32>(i)) {
                status = ProcessStatus::Error;
                break;
            }
        }
        port.read_release<float32>();
        return {status, count, 0};
    }
};

void test_block_round_trip() {
    StartBlock start;
    EndBlock end;
    auto& output = start.output_port(0);
    auto& input = end.input_port(0);
    spf::Connection<float32> connection(input, output);

    check(output.get_connection() == &connection && input.get_connection() == &connection,
          "connection should attach to both block-owned ports");
    check(end.process().status == ProcessStatus::InsufficientInput,
          "sink should report insufficient input before the source runs");

    const auto written = start.process();
    check(written.status == ProcessStatus::Success && written.consumed == 0 &&
              written.produced == batch_size,
          "source should produce one batch");

    const auto read = end.process();
    check(read.status == ProcessStatus::Success && read.consumed == batch_size && read.produced == 0,
          "sink should consume one batch with the expected sample values");
    check(connection.get_buffer_level() == 0, "sink should leave the connection empty");
}

void test_wraparound_and_backpressure() {
    spf::OutputPort output(SampleFormat::float32, "out", 3);
    spf::InputPort input(SampleFormat::float32, "in", 2);
    spf::Connection<float32> connection(input, output);
    check(connection.get_buffer_free_space() == 8,
          "twice the larger batch size should round up to eight slots");

    auto first_write = output.write_reserve<float32>(6);
    check(first_write.valid && first_write.size() == 6, "initial write reservation should succeed");
    for (std::size_t i = 0; i < first_write.size(); ++i) {
        first_write[i] = static_cast<float32>(i);
    }
    check(!input.read_buf<float32>(1).valid, "uncommitted samples should be hidden from the input");
    output.write_commit<float32>();
    check(connection.get_buffer_level() == 6, "commit should publish six samples");

    auto first_read = input.read_buf<float32>(4);
    check(first_read.valid && first_read.size() == 4, "first four samples should be readable");
    for (std::size_t i = 0; i < first_read.size(); ++i) {
        check(first_read[i] == static_cast<float32>(i), "first read should preserve sample order");
    }
    check(connection.get_buffer_free_space() == 2, "held read slots should remain occupied");
    input.read_release<float32>();
    check(connection.get_buffer_free_space() == 6, "release should make four slots reusable");

    // Write six more from slot six, leaving eight committed samples across the wrap.
    auto wrapped_write = output.write_reserve<float32>(6);
    check(wrapped_write.valid && wrapped_write.first.size() == 2 && wrapped_write.second.size() == 4,
          "second write should split at the end of the buffer");
    for (std::size_t i = 0; i < wrapped_write.size(); ++i) {
        wrapped_write[i] = static_cast<float32>(i + 6);
    }
    check(!input.read_buf<float32>(3).valid, "only two old samples should be visible before commit");
    output.write_commit<float32>();
    check(!output.write_reserve<float32>(1).valid, "full connection should reject another write");

    auto wrapped_read = input.read_buf<float32>(8);
    check(wrapped_read.valid && wrapped_read.first.size() == 4 && wrapped_read.second.size() == 4,
          "last read should span both sides of the wrap");
    for (std::size_t i = 0; i < wrapped_read.size(); ++i) {
        check(wrapped_read[i] == static_cast<float32>(i + 4), "both batches should stay in FIFO order");
    }
    check(!output.write_reserve<float32>(1).valid, "reading alone should not free a full buffer");
    input.read_release<float32>();
    check(connection.get_buffer_level() == 0 && connection.get_buffer_free_space() == 8,
          "releasing the wrapped read should restore the full capacity");
}

void test_invalid_wiring() {
    spf::OutputPort output(SampleFormat::float32, "out", 4);
    spf::InputPort wrong_input(SampleFormat::int16, "int in", 4);
    spf::OutputPort int_output(SampleFormat::int16, "int out", 4);

    check_throws<std::invalid_argument>([&] { spf::Connection<float32> connection(wrong_input, output); },
                                        "connection should reject ports with different formats");
    check_throws<std::invalid_argument>([&] { spf::Connection<float32> connection(wrong_input, int_output); },
                                        "matching port formats must also match the buffer type");
    check(output.get_connection() == nullptr && wrong_input.get_connection() == nullptr &&
              int_output.get_connection() == nullptr,
          "failed construction should leave each port unwired");

    spf::InputPort input(SampleFormat::float32, "in", 4);
    check_throws<std::logic_error>([&] { output.write_reserve<float32>(1); },
                                  "write through an unwired output should throw");
    check_throws<std::logic_error>([&] { input.read_buf<float32>(1); },
                                  "read through an unwired input should throw");

    spf::Connection<float32> connection(input, output);
    check_throws<std::logic_error>([&] { output.write_reserve<spf::int16>(1); },
                                  "output should reject a write with the wrong sample type");
    check_throws<std::logic_error>([&] { input.read_buf<spf::int16>(1); },
                                  "input should reject a read with the wrong sample type");
}

} // namespace

int main() {
    try {
        test_block_round_trip();
        test_wraparound_and_backpressure();
        test_invalid_wiring();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
