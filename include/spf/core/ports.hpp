/**
 * @file    ports.hpp
 * @author  Hunter Mills
 * @date    Nov 2026
 * @brief   Define the blocks input/ouput ports
 */

#pragma once

#include <string>
#include <utility>
#include "types/data_types.hpp"
#include "../buffers/ring_buffer.hpp"

namespace spf {

    class ConnectionBase;

    class Port {
        public:
            Port(SampleFormat format, std::string name, size_t batch_size) :
                name_(std::move(name)), format_(format), batch_size_(batch_size) {}

            virtual ~Port() = default;

            SampleFormat get_format() const noexcept { return format_; }

            const std::string& get_name() const noexcept { return name_;   }

            const size_t get_batch_size() { return batch_size_; }

            void set_connection_base(ConnectionBase* conn) { connection_ = conn; }

            ConnectionBase* get_connection() { return connection_; }

        private:
            std::string name_;
            SampleFormat format_;
            size_t batch_size_;
            ConnectionBase* connection_ = nullptr;
    };

    class InputPort : public Port {
        public:
            using Port::Port;

            /* The following functions are implemented in connection.hpp since Port cannot see
             * connection methods */
            template<typename T>
            BufferView<const T> read_buf(std::size_t count);

            template <typename T>
            void read_release();
    };

    class OutputPort : public Port {
        public:
            using Port::Port;

            /* The following functions are implemented in connection.hpp since Port cannot see
             * connection methods */
            template<typename T>
            BufferView<T> write_reserve(std::size_t count);

            template <typename T>
            void write_commit();
    };

}   /* namespace spf */
