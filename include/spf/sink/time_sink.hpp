/**
 * @file    time_sink.hpp
 * @author  Hunter Mills
 * @date    Nov 2026
 * @brief   Handle rolling buffer for a time sink
 */

#pragma once

#include <vector>
#include <cmath>
#include <complex>
#include <numbers>
#include "spf/buffers/rolling_buffer.hpp"
#include "spf/core/block.hpp"
#include "spf/core/types/type_traits.hpp"
#include "spf/core/connection.hpp"

namespace spf {

    template <typename T>
    class TimePlot : public Block {
        public:
            /* Continuous sinusiodal generator */
            explicit TimePlot(std::string name, std::size_t nsamp) :
                Block({spf::InputPort(spf::sample_format_v<T>, "in", 1024)}, {},
                std::move(name)),
                nsamp_(nsamp),
                buf_(nsamp) {}

            ProcessResult process(std::span<const InputView> inputs,
                                    std::span<const OutputView> outputs) override {
                if (inputs.size() != 1 || outputs.size() != 0)
                    return {ProcessStatus::Error, 0, 0};

                const auto input = cast_input_view<T>(inputs[0]);
                const auto count = input.size();
                if (count == 0)
                    return {ProcessStatus::Error, 0, 0};

                for (int i = 0; i < count; i++)
                    buf_.rolling_buf_update(input[i]);

                return {ProcessStatus::Success, count, 0};
            }

            WorkRequest plan_work() override {
                /* Derive the number of samples the block wants */
                InputPort& in_port = input_port(0);
                Connection<T>* in_conn = dynamic_cast<Connection<T>*>(in_port.get_connection());

                if (in_conn == nullptr)
                    throw std::logic_error("Time Sink requires one connections");

                const auto available = in_conn->get_buffer_level();
                const bool upstream_done = in_conn->get_upstream().get_writes_done();

                if (available == 0) {
                    return {upstream_done ? WorkStatus::Finished : WorkStatus::Waiting, 0, 0};
                }

                return {WorkStatus::Ready, available, 0};
            }

            std::vector<T> get_snapshot() { return buf_.rolling_buf_get(); }

            typename RollingBuffer<T>::Snapshot get_plot_snapshot() { return buf_.rolling_buf_snapshot(); }

            std::size_t get_nsamp() { return nsamp_; }

        private:
            std::size_t nsamp_;
            RollingBuffer<T> buf_;
    };
}
