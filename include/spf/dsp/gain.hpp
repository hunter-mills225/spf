/**
 * @file    gain.hpp
 * @author  Hunter Mills
 * @date    Nov 2026
 * @brief   DSP Block to apply gain to a signal
 */

#pragma once

#include <cstddef>
#include <span>
#include <vector>
#include "../core/block.hpp"
#include "../core/types/type_traits.hpp"
#include "../core/connection.hpp"
#include "spf/buffers/ring_buffer.hpp"
#include "spf/core/ports.hpp"
#include "spf/core/types/data_types.hpp"
#include "spf/buffers/buffer_view.hpp"

namespace spf {

    template <typename T>
    class Gain : public Block {
        public:
            /* Continuous sinusiodal generator */
            explicit Gain(std::string name, float gain) :
                Block({spf::InputPort(spf::sample_format_v<T>, "in", 32)},
                    {spf::OutputPort(spf::sample_format_v<T>, "out", 32)},
                std::move(name)),
                gain_(gain)
                {}

            ProcessResult process(std::span<const InputView> inputs,
                                  std::span<const OutputView> outputs) override {
                if (inputs.size() != 1 || outputs.size() != 1) {
                    return {ProcessStatus::Error, 0, 0};
                }

                const auto input = cast_input_view<T>(inputs[0]);
                const auto output = cast_output_view<T>(outputs[0]);
                const auto count = input.size();
                if (count == 0 || output.size() != count) {
                    return {ProcessStatus::Error, 0, 0};
                }

                for (std::size_t i = 0; i < count; ++i) {
                    if constexpr (sample_format_v<T> == SampleFormat::complex64 ||
                                  sample_format_v<T> == SampleFormat::complex128) {
                        output[i] = input[i] * static_cast<typename T::value_type>(gain_);
                    } else {
                        output[i] = static_cast<T>(input[i] * gain_);
                    }
                }

                return {ProcessStatus::Success, count, count};
            }

            WorkRequest plan_work() override {
                /* Derive the number of samples the block wants */
                InputPort& in_port = input_port(0);
                Connection<T>* in_conn = dynamic_cast<Connection<T>*>(in_port.get_connection());

                OutputPort& out_port = output_port(0);
                Connection<T>* out_conn = dynamic_cast<Connection<T>*>(out_port.get_connection());

                if (in_conn == nullptr || out_conn == nullptr) {
                    throw std::logic_error("Gain requires two matching connections");
                }

                const auto available = in_conn->get_buffer_level();
                const bool upstream_done = in_conn->get_upstream().get_writes_done();

                if (upstream_done && available == 0) {
                    return {WorkStatus::Finished, 0, 0};
                }

                if (!upstream_done && available < transfer_size_) {
                    return {WorkStatus::Waiting, 0, 0};
                }

                const auto count = std::min(available, transfer_size_);
                if (out_conn->get_buffer_free_space() < count) {
                    return {WorkStatus::Waiting, 0, 0};
                }

                return {WorkStatus::Ready, count, count};
            }

        private:
            float gain_;
            std::size_t transfer_size_ = 32;
    };
}
