/**
 * @file    connection.hpp
 * @author  Hunter Mills
 * @date    Nov 2026
 * @brief   This class represents the connection betwee blocks. It holds all common memeory.
 */

#pragma once

#include <algorithm>
#include <cstddef>
#include <stdexcept>
#include "metadata.hpp"
#include "../buffers/ring_buffer.hpp"
#include "ports.hpp"
#include "types/type_traits.hpp"

namespace spf {

    class ConnectionBase {
    public:
        virtual ~ConnectionBase() = default;
    };

    template <typename T>
    class Connection : public ConnectionBase {
        private:
            StreamMetadata meta_;
            OutputPort& upstream_;
            InputPort& downstream_;
            size_t block_size_;
            RingBuffer<T> buffer_;

        public:
            Connection(InputPort& downstream, OutputPort& upstream):
                upstream_(upstream), downstream_(downstream),
                block_size_(std::bit_ceil(2 * std::max(upstream_.get_batch_size(),
                    downstream_.get_batch_size()))),
                buffer_(RingBuffer<T>(block_size_)) {
                    if (upstream.get_format() != downstream.get_format())
                        throw std::invalid_argument(
                            "SPF: Connection InputPort and OutputPort sample format must match");
                    if (sample_format_v<T> != upstream.get_format())
                        throw std::invalid_argument(
                            "SPF: Connection Port formats must match buffer format");
                    upstream_.set_connection_base(this);
                    downstream_.set_connection_base(this);
                }

            size_t get_buffer_level() { return buffer_.ring_available(); }

            size_t get_buffer_free_space() { return buffer_.ring_free_space(); }

            void set_metadata(StreamMetadata meta) { meta_ = meta; }

            StreamMetadata get_metadata() { return meta_; }

            BufferView<T> write_reserve(std::size_t count) { return buffer_.ring_reserve(count); }

            void write_commit() { buffer_.ring_commit(); }

            BufferView<const T> read_buf(std::size_t count) { return buffer_.ring_read(count); }

            void read_release() { buffer_.ring_release(); }

            InputPort& get_downstream() { return downstream_; }

            OutputPort& get_upstream() { return upstream_; }
    };

    /* Implement port.hpp connection specific functions */
    template <typename T>
    BufferView<T> OutputPort::write_reserve(std::size_t count) {
        auto* connection = dynamic_cast<Connection<T>*>(get_connection());
        if (connection == nullptr) {
            throw std::logic_error("Output port is unwired or has the wrong sample type");
        }

        return connection->write_reserve(count);
    }

    template <typename T>
    void OutputPort::write_commit() {
        auto* connection = dynamic_cast<Connection<T>*>(get_connection());
        if (connection == nullptr) {
            throw std::logic_error("Output port is unwired or has the wrong sample type");
        }
        connection->write_commit();
    }

    template <typename T>
    BufferView<const T> InputPort::read_buf(std::size_t count) {
        auto* connection = dynamic_cast<Connection<T>*>(get_connection());
        if (connection == nullptr) {
            throw std::logic_error("Output port is unwired or has the wrong sample type");
        }

        return connection->read_buf(count);
    }

    template <typename T>
    void InputPort::read_release() {
        auto* connection = dynamic_cast<Connection<T>*>(get_connection());
        if (connection == nullptr) {
            throw std::logic_error("Output port is unwired or has the wrong sample type");
        }
        connection->read_release();
    }

    template <typename T>
    bool InputPort::get_reads_done() {
        auto* connection = dynamic_cast<Connection<T>*>(get_connection());
        if (connection == nullptr) {
            throw std::logic_error("Output port is unwired or has the wrong sample type");
        }

        bool writes_done = connection->get_upstream().get_writes_done();

        return writes_done && connection->get_buffer_level() == 0;
    }

}   /* namespace spf */
