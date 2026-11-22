/**
 * @file    tee.hpp
 * @author  Hunter Mills
 * @date    Nov 2026
 * @brief   Split a single input stream into N output streams.
 */

#pragma once

#include <cstddef>
#include <span>
#include <vector>
#include <iostream>
#include "spf/core/block.hpp"
#include "spf/core/connection.hpp"

namespace spf {

    template <typename T>
    class Tee : public Block {
        public:
            explicit Tee(std::string name, int N) :
                Block({spf::InputPort(spf::sample_format_v<T>, "in", 32)},
                    make_output_ports(N),
                std::move(name)),
                N_(N)
                {}

            ProcessResult process(std::span<const InputView> inputs,
                                  std::span<const OutputView> outputs) override {
                if (inputs.size() != 1 || outputs.size() != N_) {
                    return {ProcessStatus::Error, 0, 0};
                }

                const auto input = cast_input_view<T>(inputs[0]);
                const auto count = input.size();

                for (int i = 0; i < get_out_ports(); i++) {
                    const auto output = cast_output_view<T>(outputs[i]);

                    if (count == 0 || output.size() != count) {
                        return {ProcessStatus::Error, 0, 0};
                    }

                    for (std::size_t j = 0; j < count; j++) {
                        output[j] = input[j];
                    }
                }

                return {ProcessStatus::Success, count, N_*count};
            }

            WorkRequest plan_work() override {
                /* Derive the number of samples the block wants */
                InputPort& in_port = input_port(0);
                Connection<T>* in_conn = dynamic_cast<Connection<T>*>(in_port.get_connection());
                if (in_conn == nullptr)
                    throw std::logic_error("Tee requires one input connections");

                const auto available = in_conn->get_buffer_level();
                const bool upstream_done = in_conn->get_upstream().get_writes_done();
                const auto count = std::min(available, transfer_size_);

                for (int i = 0; i < get_out_ports(); i++) {
                    OutputPort& out_port = output_port(i);
                    Connection<T>* out_conn = dynamic_cast<Connection<T>*>(out_port.get_connection());

                    if (out_conn == nullptr)
                        throw std::logic_error("Tee output connections");

                    if (out_conn->get_buffer_free_space() < count)
                        return {WorkStatus::Waiting, 0, 0};
                }

                if (upstream_done && available == 0) {
                    return {WorkStatus::Finished, 0, 0};
                }

                if (!upstream_done && available < transfer_size_) {
                    return {WorkStatus::Waiting, 0, 0};
                }

                return {WorkStatus::Ready, count, count};
            }

        private:
            int N_;
            std::size_t transfer_size_ = 32;

            static std::vector<spf::OutputPort> make_output_ports(std::size_t count) {
                std::vector<spf::OutputPort> ports;
                ports.reserve(count);

                for (std::size_t i = 0; i < count; ++i) {
                    ports.emplace_back(spf::sample_format_v<T>, "out_" + std::to_string(i), 32);
                }
                return ports;
            }
    };
}
