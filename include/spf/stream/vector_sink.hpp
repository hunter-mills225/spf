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

            ProcessResult process() {
                ProcessResult result;
                InputPort& port = input_port(0);
                auto* connection = dynamic_cast<spf::Connection<T>*>(port.get_connection());
                size_t level = connection->get_buffer_level();

                if (connection->get_upstream().get_writes_done() && level == 0)
                    return {ProcessStatus::Finished, 0, 0};

                BufferView<const T> buf = connection->read_buf(level);
                if (buf.valid) {
                    for (int i = 0; i < level; i++)
                        vec_.push_back(buf[i]);
                    result.status = ProcessStatus::Success;
                    result.consumed = level;
                    result.produced = 0;
                    connection->read_release();
                    return result;
                }

                result.status = ProcessStatus::InsufficientInput;
                result.consumed = 0;
                result.produced = 0;
                return result;
            }

            bool is_ready() {
                InputPort& port = input_port(0);
                auto* connection = dynamic_cast<spf::Connection<T>*>(port.get_connection());
                return connection != nullptr && (connection->get_buffer_level() > 0 ||
                    connection->get_upstream().get_writes_done());
            }

            std::vector<T> get_vector() { return vec_; }

        private:
            std::vector<T> vec_;
    };
}
