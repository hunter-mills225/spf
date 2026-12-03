/**
 * @file    fir_filter.hpp
 * @author  Hunter Mills
 * @date    Nov 2026
 * @brief   DSP Block to filter input signal
 */

#pragma once

#include <algorithm>
#include <cstddef>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>
#include "spf/core/block.hpp"
#include "spf/core/connection.hpp"
#include "spf/primitives/fir.hpp"

namespace spf {

    template <typename T>
    class FirFilter : public Block {
        public:
            explicit FirFilter(std::string name, std::vector<T> taps) :
                Block({spf::InputPort(spf::sample_format_v<T>, "in", taps.size())},
                    {spf::OutputPort(spf::sample_format_v<T>, "out", taps.size())},
                std::move(name)),
                fir_(std::move(taps)) {}

            ProcessResult process(std::span<const InputView> inputs,
                                  std::span<const OutputView> outputs) override {
                if (inputs.size() != 1 || outputs.size() != 1) {
                    return {ProcessStatus::Error, 0, 0};
                }

                const auto input = cast_input_view<T>(inputs[0]);
                const auto output = cast_output_view<T>(outputs[0]);
                const auto consumed = input.size();
                const auto produced = output.size();
                const bool draining = consumed == 0;
                if (produced == 0 || (draining ? produced > tail_remaining() : produced != consumed)) {
                    return {ProcessStatus::Error, 0, 0};
                }

                if (draining) {
                    fir_.drain(output.first);
                    fir_.drain(output.second);
                } else {
                    for (std::size_t i = 0; i < produced; ++i)
                        output[i] = fir_.get_next(input[i]);
                }
                return {ProcessStatus::Success, consumed, produced};
            }

            std::size_t tail_remaining() const noexcept { return fir_.tail_remaining(); }

            WorkRequest plan_work() override {
                /* Derive the number of samples the block wants */
                InputPort& in_port = input_port(0);
                Connection<T>* in_conn = dynamic_cast<Connection<T>*>(in_port.get_connection());

                OutputPort& out_port = output_port(0);
                Connection<T>* out_conn = dynamic_cast<Connection<T>*>(out_port.get_connection());

                if (in_conn == nullptr || out_conn == nullptr) {
                    throw std::logic_error("FIR filter requires two matching connections");
                }

                const auto available = in_conn->get_buffer_level();
                const bool upstream_done = in_conn->get_upstream().get_writes_done();
                const auto output_free = out_conn->get_buffer_free_space();

                if (upstream_done && available == 0) {
                    const auto tail = tail_remaining();
                    if (tail == 0) {
                        return {WorkStatus::Finished, 0, 0};
                    }
                    const auto count = std::min(tail, output_free);
                    if (count == 0) {
                        return {WorkStatus::Waiting, 0, 0};
                    }
                    return {WorkStatus::Ready, 0, count};
                }

                const auto transfer_size = fir_.ntaps();
                if (!upstream_done && available < transfer_size) {
                    return {WorkStatus::Waiting, 0, 0};
                }

                const auto count = std::min(available, transfer_size);
                if (output_free < count) {
                    return {WorkStatus::Waiting, 0, 0};
                }

                return {WorkStatus::Ready, count, count};
            }

        private:
            primitives::Fir<T> fir_;
    };
}
