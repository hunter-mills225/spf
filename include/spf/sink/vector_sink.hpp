/**
 * @file    vector_sink.hpp
 * @author  Hunter Mills
 * @date    Nov 2026
 * @brief   Block that holds a vector of all samples inserted for post processing
 */

#pragma once

#include <vector>
#include <cmath>
#include <complex>
#include <numbers>
#include "../core/block.hpp"
#include "../core/types/type_traits.hpp"
#include "../core/connection.hpp"

namespace spf {

    template <typename T>
    class VectorSink : public Block {
        public:
            /* Continuous sinusiodal generator */
            explicit VectorSink(std::string name) :
                Block({spf::InputPort(spf::sample_format_v<T>, "in", 1024)}, {},
                std::move(name))
                {}

            ProcessResult process(std::span<const InputView> inputs,
                                    std::span<const OutputView> outputs) override {
                if (inputs.size() != 1 || outputs.size() != 0)
                    return {ProcessStatus::Error, 0, 0};

                const auto input = cast_input_view<T>(inputs[0]);
                const auto count = input.size();
                if (count == 0)
                    return {ProcessStatus::Error, 0, 0};

                for (int i = 0; i < count; i++)
                    vec_.push_back(static_cast<T>(input[i]));

                return {ProcessStatus::Success, count, 0};
            }

            WorkRequest plan_work() override {
                /* Derive the number of samples the block wants */
                InputPort& in_port = input_port(0);
                Connection<T>* in_conn = dynamic_cast<Connection<T>*>(in_port.get_connection());

                if (in_conn == nullptr)
                    throw std::logic_error("Vector Sink requires one connections");

                const auto available = in_conn->get_buffer_level();
                const bool upstream_done = in_conn->get_upstream().get_writes_done();

                if (upstream_done && available == 0) {
                    return {WorkStatus::Finished, 0, 0};
                }

                if (!upstream_done && available == 0) {
                    return {WorkStatus::Waiting, 0, 0};
                }

                return {WorkStatus::Ready, available, 0};
            }

            std::vector<T> get_vector() { return vec_; }

        private:
            std::vector<T> vec_;
    };
}
