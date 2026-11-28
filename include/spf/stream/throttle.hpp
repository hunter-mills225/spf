/**
 * @file    throttle.hpp
 * @author  Hunter Mills
 * @date    Nov 2026
 * @brief   Limit a flowgraphs throughput to the sample rate such that resources arent wasted.
 */

#pragma once

#include <cstddef>
#include <span>
#include <vector>
#include <chrono>
#include <future>
#include <stdexcept>
#include "spf/core/block.hpp"
#include "spf/core/types/type_traits.hpp"
#include "spf/core/connection.hpp"

namespace spf {

    using Clock = std::chrono::steady_clock;

    template <typename T>
    class Throttle : public Block {
        public:
            /* Continuous sinusiodal generator */
            explicit Throttle(std::string name, float fs) :
                Block({spf::InputPort(spf::sample_format_v<T>, "in", 16)},
                    {spf::OutputPort(spf::sample_format_v<T>, "out", 16)},
                std::move(name)),
                fs_(fs),
                emitted_(0) {
                    if (fs < 0 || fs == NAN)
                        throw std::logic_error("Throtle needs a positive fs and real number");
                }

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

                if (emitted_ == 0)
                    started_ = Clock::now();
                for (std::size_t i = 0; i < count; ++i)
                    output[i] = input[i];

                emitted_ += count;
                const auto elapsed = std::chrono::duration<double>(static_cast<double>(emitted_) / fs_);
                std::this_thread::sleep_until(started_ + std::chrono::duration_cast<Clock::duration>(elapsed));

                return {ProcessStatus::Success, count, count};
            }

            WorkRequest plan_work() override {
                /* Derive the number of samples the block wants */
                InputPort& in_port = input_port(0);
                Connection<T>* in_conn = dynamic_cast<Connection<T>*>(in_port.get_connection());

                OutputPort& out_port = output_port(0);
                Connection<T>* out_conn = dynamic_cast<Connection<T>*>(out_port.get_connection());

                if (in_conn == nullptr || out_conn == nullptr) {
                    throw std::logic_error("Throttle requires two matching connections");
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
            float fs_;
            std::size_t emitted_;
            Clock::time_point started_;
            std::size_t transfer_size_ = 16;
    };
}
