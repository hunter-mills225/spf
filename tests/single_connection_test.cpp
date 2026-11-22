#include "spf/core/block.hpp"
#include "spf/core/connection.hpp"

#include <cstddef>
#include <iostream>
#include <span>
#include <stdexcept>

namespace {

using spf::float32;
using spf::ProcessStatus;
using spf::SampleFormat;
using spf::WorkStatus;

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

    spf::WorkRequest plan_work() override {
        auto* connection = dynamic_cast<spf::Connection<float32>*>(output_port(0).get_connection());
        if (connection && connection->get_buffer_free_space() >= batch_size) {
            return {WorkStatus::Ready, 0, batch_size};
        }
        return {WorkStatus::Waiting, 0, 0};
    }

    spf::ProcessResult process(std::span<const spf::InputView> inputs,
                               std::span<const spf::OutputView> outputs) override {
        if (!inputs.empty() || outputs.size() != 1) {
            return {ProcessStatus::Error, 0, 0};
        }

        const auto view = spf::cast_output_view<float32>(outputs[0]);
        const auto count = view.size();
        for (std::size_t i = 0; i < count; ++i) {
            view[i] = static_cast<float32>(i);
        }
        return {ProcessStatus::Success, 0, count};
    }
};

class EndBlock final : public spf::Block {
public:
    EndBlock() : Block({spf::InputPort(SampleFormat::float32, "end", batch_size)}, {}, "end") {}

    spf::WorkRequest plan_work() override {
        auto* connection = dynamic_cast<spf::Connection<float32>*>(input_port(0).get_connection());
        if (connection && connection->get_buffer_level() >= batch_size) {
            return {WorkStatus::Ready, batch_size, 0};
        }
        return {WorkStatus::Waiting, 0, 0};
    }

    spf::ProcessResult process(std::span<const spf::InputView> inputs,
                               std::span<const spf::OutputView> outputs) override {
        if (inputs.size() != 1 || !outputs.empty()) {
            return {ProcessStatus::Error, 0, 0};
        }

        const auto view = spf::cast_input_view<float32>(inputs[0]);
        const auto count = view.size();
        for (std::size_t i = 0; i < count; ++i) {
            if (view[i] != static_cast<float32>(i)) {
                return {ProcessStatus::Error, 0, 0};
            }
        }
        return {ProcessStatus::Success, count, 0};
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
    check(end.plan_work().status == WorkStatus::Waiting,
          "sink should wait for input before the source runs");

    const auto write_request = start.plan_work();
    check(write_request.status == WorkStatus::Ready && write_request.input_count == 0 &&
              write_request.output_count == batch_size,
          "source should request one batch");
    const auto write_view = output.reserve_output_view(write_request.output_count);
    check(write_view.has_value(), "source reservation should fit in the connection");
    const spf::OutputView outputs[]{*write_view};
    const auto written = start.process({}, outputs);
    check(written.status == ProcessStatus::Success && written.consumed == 0 &&
              written.produced == batch_size,
          "source should produce one batch");
    output.write_commit();

    const auto read_request = end.plan_work();
    check(read_request.status == WorkStatus::Ready && read_request.input_count == batch_size &&
              read_request.output_count == 0,
          "sink should request the committed batch");
    const auto read_view = input.reserve_input_view(read_request.input_count);
    check(read_view.has_value(), "sink reservation should contain the committed samples");
    const spf::InputView inputs[]{*read_view};
    const auto read = end.process(inputs, {});
    check(read.status == ProcessStatus::Success && read.consumed == batch_size && read.produced == 0,
          "sink should consume one batch with the expected sample values");
    input.read_release();
    check(connection.get_buffer_level() == 0, "sink should leave the connection empty");
}

void test_wraparound_and_backpressure() {
    spf::OutputPort output(SampleFormat::float32, "out", 3);
    spf::InputPort input(SampleFormat::float32, "in", 2);
    spf::Connection<float32> connection(input, output);
    check(connection.get_buffer_free_space() == 8,
          "twice the larger batch size should round up to eight slots");

    const auto first_write_view = output.reserve_output_view(6);
    check(first_write_view.has_value(), "initial write reservation should succeed");
    const auto first_write = spf::cast_output_view<float32>(*first_write_view);
    check(first_write.size() == 6, "initial write should reserve six slots");
    for (std::size_t i = 0; i < first_write.size(); ++i) {
        first_write[i] = static_cast<float32>(i);
    }
    check(!input.reserve_input_view(1), "uncommitted samples should be hidden from the input");
    output.write_commit();
    check(connection.get_buffer_level() == 6, "commit should publish six samples");

    const auto first_read_view = input.reserve_input_view(4);
    check(first_read_view.has_value(), "first four samples should be readable");
    const auto first_read = spf::cast_input_view<float32>(*first_read_view);
    check(first_read.size() == 4, "first read should reserve four samples");
    for (std::size_t i = 0; i < first_read.size(); ++i) {
        check(first_read[i] == static_cast<float32>(i), "first read should preserve sample order");
    }
    check(connection.get_buffer_free_space() == 2, "held read slots should remain occupied");
    input.read_release();
    check(connection.get_buffer_free_space() == 6, "release should make four slots reusable");

    // Write six more from slot six, leaving eight committed samples across the wrap.
    const auto wrapped_write_view = output.reserve_output_view(6);
    check(wrapped_write_view.has_value(), "wrapped write reservation should succeed");
    const auto wrapped_write = spf::cast_output_view<float32>(*wrapped_write_view);
    check(wrapped_write.first.size() == 2 && wrapped_write.second.size() == 4,
          "second write should split at the end of the buffer");
    for (std::size_t i = 0; i < wrapped_write.size(); ++i) {
        wrapped_write[i] = static_cast<float32>(i + 6);
    }
    check(!input.reserve_input_view(3), "only two old samples should be visible before commit");
    output.write_commit();
    check(!output.reserve_output_view(1), "full connection should reject another write");

    const auto wrapped_read_view = input.reserve_input_view(8);
    check(wrapped_read_view.has_value(), "wrapped read reservation should succeed");
    const auto wrapped_read = spf::cast_input_view<float32>(*wrapped_read_view);
    check(wrapped_read.first.size() == 4 && wrapped_read.second.size() == 4,
          "last read should span both sides of the wrap");
    for (std::size_t i = 0; i < wrapped_read.size(); ++i) {
        check(wrapped_read[i] == static_cast<float32>(i + 4), "both batches should stay in FIFO order");
    }
    check(!output.reserve_output_view(1), "reading alone should not free a full buffer");
    input.read_release();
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
    check_throws<std::logic_error>([&] { output.reserve_output_view(1); },
                                  "write through an unwired output should throw");
    check_throws<std::logic_error>([&] { input.reserve_input_view(1); },
                                  "read through an unwired input should throw");

    spf::Connection<float32> connection(input, output);
    const auto write_view = output.reserve_output_view(1);
    check(write_view.has_value(), "wired output should allow a write reservation");
    check_throws<std::logic_error>([&] { spf::cast_output_view<spf::int16>(*write_view); },
                                  "output cast should reject the wrong sample type");
    spf::cast_output_view<float32>(*write_view)[0] = 1.0f;
    output.write_commit();

    const auto read_view = input.reserve_input_view(1);
    check(read_view.has_value(), "wired input should allow a committed sample to be read");
    check_throws<std::logic_error>([&] { spf::cast_input_view<spf::int16>(*read_view); },
                                  "input cast should reject the wrong sample type");
    input.read_release();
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
