#include "spf/core/block.hpp"

#include <cstddef>
#include <iostream>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>

namespace {

using spf::SampleFormat;

template <typename Input, typename Output>
class TestBlock final : public spf::Block {
public:
    TestBlock()
        : Block({Input(SampleFormat::float32, "signal", 32),
                 Input(SampleFormat::int16, "control", 32)},
                {Output(SampleFormat::complex64, "result", 32)}, "test_block") {}

    spf::WorkRequest plan_work() override {
        return {spf::WorkStatus::Waiting, 0, 0};
    }

    spf::ProcessResult process(std::span<const spf::InputView>,
                               std::span<const spf::OutputView>) override {
        return {spf::ProcessStatus::Success, 0, 0};
    }
};

void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void check_port(const spf::Port& port, std::string_view name, SampleFormat format) {
    check(port.get_name() == name, "port name should match its configuration");
    check(port.get_format() == format, "port format should match its configuration");
}

template <typename AccessPort>
void check_out_of_range(AccessPort access_port, const char* message) {
    try {
        access_port();
    } catch (const std::out_of_range&) {
        return;
    }
    throw std::runtime_error(message);
}

template <typename Input, typename Output>
void test_block_ports() {
    if constexpr (!std::is_constructible_v<Input, SampleFormat, std::string, std::size_t> ||
                  !std::is_constructible_v<Output, SampleFormat, std::string, std::size_t>) {
        throw std::runtime_error("InputPort and OutputPort must accept a sample format, name, and batch size");
    } else {
        TestBlock<Input, Output> block;
        const spf::Block& const_block = block;
        check(block.get_name() == "test_block", "block should expose its configured name");
        check(block.get_in_ports() == 2, "block should expose two input ports");
        check(block.get_out_ports() == 1, "block should expose one output port");

        check_port(block.input_port(0), "signal", SampleFormat::float32);
        check_port(const_block.input_port(1), "control", SampleFormat::int16);
        check_port(block.output_port(0), "result", SampleFormat::complex64);
        check_port(const_block.output_port(0), "result", SampleFormat::complex64);

        check_out_of_range([&] { block.input_port(2); }, "input index 2 should throw");
        check_out_of_range([&] { const_block.input_port(2); }, "const input index 2 should throw");
        check_out_of_range([&] { block.output_port(1); }, "output index 1 should throw");
        check_out_of_range([&] { const_block.output_port(1); }, "const output index 1 should throw");
    }
}

} // namespace

int main() {
    try {
        test_block_ports<spf::InputPort, spf::OutputPort>();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
