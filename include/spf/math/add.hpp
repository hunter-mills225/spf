/**
 * @file    add.hpp
 * @author  Hunter Mills
 * @date    Nov 2026
 * @brief   Add two streams together.
 */

#pragma once

#include <algorithm>
#include <cstddef>
#include <span>
#include <stdexcept>
#include <vector>
#include <iostream>
#include "spf/buffers/buffer_view.hpp"
#include "spf/core/block.hpp"
#include "spf/core/connection.hpp"
#include "spf/core/ports.hpp"

namespace spf {

    template <typename T>
    class Add : public Block {
        public:
            explicit Add(std::string name, int N) :
                Block(make_input_ports(N),
                    {spf::OutputPort(spf::sample_format_v<T>, "out", 32)},
                std::move(name)),
                ports_done_(get_in_ports(), false) {}

            ProcessResult process(std::span<const InputView> inputs,
                                  std::span<const OutputView> outputs) override {
                if (inputs.size() != get_in_ports() || outputs.size() != 1) {
                    return {ProcessStatus::Error, 0, 0};
                }
                const auto output = cast_output_view<T>(outputs[0]);
                const auto count = output.size();
                if (count == 0) {
                    return {ProcessStatus::Error, 0, 0};
                }

                std::size_t num_adds = 0;
                for (std::size_t i = 0; i < count; ++i) {
                    num_adds = 0;
                    output[i] = T{};
                    for (std::size_t j = 0; j < inputs.size(); ++j) {
                        if (ports_done_[j]) {
                            continue;
                        }
                        const auto input = cast_input_view<T>(inputs[j]);

                        if (input.size() != count) {
                            return {ProcessStatus::Error, 0, 0};
                        }

                        output[i] += input[i];
                        ++num_adds;
                    }
                }

                return {ProcessStatus::Success, num_adds*count, count};
            }

            WorkRequest plan_work() override {
                /* Derive the number of samples the block wants */
                OutputPort& out_port = output_port(0);
                Connection<T>* out_conn = dynamic_cast<Connection<T>*>(out_port.get_connection());
                if (out_conn == nullptr)
                    throw std::logic_error("Add requires one output connection");

                std::size_t count = std::min(transfer_size_, out_conn->get_buffer_free_space());
                std::size_t done_cnt = 0;

                for (std::size_t i = 0; i < get_in_ports(); ++i) {
                    InputPort& in_port = input_port(i);
                    Connection<T>* in_conn = dynamic_cast<Connection<T>*>(in_port.get_connection());
                    if (in_conn == nullptr)
                        throw std::logic_error("Add requires all input connections");

                    const bool upstream_done = in_conn->get_upstream().get_writes_done();
                    const auto available = in_conn->get_buffer_level();
                    ports_done_[i] = upstream_done && available == 0;
                    if (ports_done_[i]) {
                        ++done_cnt;
                        continue;
                    }

                    count = std::min(count, available);
                }

                if (done_cnt == get_in_ports())
                    return {WorkStatus::Finished, 0, 0};
                if (count == 0)
                    return {WorkStatus::Waiting, 0, 0};
                if (done_cnt == 0)
                    return {WorkStatus::Ready, count, count};

                WorkRequest request{WorkStatus::Ready, 0, count};
                request.input_counts.resize(get_in_ports(), count);
                for (std::size_t i = 0; i < get_in_ports(); ++i) {
                    if (ports_done_[i])
                        request.input_counts[i] = 0;
                }
                return request;
            }

        private:
            std::size_t transfer_size_ = 32;
            std::vector<bool> ports_done_;

            static std::vector<spf::InputPort> make_input_ports(int count) {
                if (count < 2) {
                    throw std::invalid_argument("Add requires at least two input port");
                }
                const auto port_count = static_cast<std::size_t>(count);
                std::vector<spf::InputPort> ports;
                ports.reserve(port_count);

                for (std::size_t i = 0; i < port_count; ++i) {
                    ports.emplace_back(spf::sample_format_v<T>, "in_" + std::to_string(i), 32);
                }
                return ports;
            }
    };
}
