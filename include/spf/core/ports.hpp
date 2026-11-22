/**
 * @file    ports.hpp
 * @author  Hunter Mills
 * @date    Nov 2026
 * @brief   Define the blocks input/ouput ports
 */

#pragma once

#include <string>
#include <utility>
#include <optional>
#include "types/data_types.hpp"
#include "../buffers/ring_buffer.hpp"
#include "../buffers/buffer_view.hpp"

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

            bool is_connected() const noexcept { return connection_ != nullptr; }

        private:
            std::string name_;
            SampleFormat format_;
            size_t batch_size_;
            ConnectionBase* connection_ = nullptr;
    };

    class InputPort : public Port {
        private:
            bool reads_done_;
        public:
            using Port::Port;

            /* The following functions are implemented in connection.hpp since Port cannot see
             * connection methods */
            std::optional<InputView> reserve_input_view(std::size_t count);

            void read_release();

            template<typename T>
            bool get_reads_done();

            void cancel_buffer_read();
    };

    class OutputPort : public Port {
        private:
            bool writes_done_ = false;

        public:
            using Port::Port;

            void set_done(bool done) { writes_done_ = done; }

            bool get_writes_done() { return writes_done_; }

            std::optional<OutputView> reserve_output_view(std::size_t count);

            /* The following functions are implemented in connection.hpp since Port cannot see
             * connection methods */
            void write_commit();

            void cancel_buffer_write();
    };

}   /* namespace spf */
