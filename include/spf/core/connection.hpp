/**
 * @file    connection.hpp
 * @author  Hunter Mills
 * @date    Nov 2026
 * @brief   This class represents the connection betwee blocks. It holds all common memeory.
 */

#pragma once

#include <algorithm>
#include <cstddef>
#include <optional>
#include <stdexcept>
#include "metadata.hpp"
#include "../buffers/ring_buffer.hpp"
#include "ports.hpp"
#include "types/type_traits.hpp"
#include "../buffers/buffer_view.hpp"

namespace spf {

    class ConnectionBase {
    public:
        virtual ~ConnectionBase() = default;
        virtual std::optional<InputView> reserve_input_view(std::size_t count) = 0;
        virtual std::optional<OutputView> reserve_output_view(std::size_t count) = 0;
        virtual void cancel_buffer_read() = 0;
        virtual void cancel_buffer_write() = 0;
        virtual void read_release() = 0;
        virtual void write_commit() = 0;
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

            void cancel_buffer_read() override { buffer_.ring_read_cancel(); }

            void cancel_buffer_write() override { buffer_.ring_write_cancel(); }

            size_t get_buffer_level() { return buffer_.ring_available(); }

            size_t get_buffer_free_space() { return buffer_.ring_free_space(); }

            void set_metadata(StreamMetadata meta) { meta_ = meta; }

            StreamMetadata get_metadata() { return meta_; }

            BufferView<T> write_reserve(std::size_t count) { return buffer_.ring_reserve(count); }

            void write_commit() override { buffer_.ring_commit(); }

            BufferView<const T> read_buf(std::size_t count) { return buffer_.ring_read(count); }

            void read_release() override { buffer_.ring_release(); }

            InputPort& get_downstream() { return downstream_; }

            OutputPort& get_upstream() { return upstream_; }

            std::optional<InputView> reserve_input_view(std::size_t count) override {
                const auto view = read_buf(count);
                if (!view.valid) {
                    return std::nullopt;
                }

                return InputView{sample_format_v<T>,
                                 view.first.data(), view.first.size(),
                                 view.second.data(), view.second.size()};
            }

            std::optional<OutputView> reserve_output_view(std::size_t count) override {
                const auto view = write_reserve(count);
                if (!view.valid) {
                    return std::nullopt;
                }

                return OutputView{sample_format_v<T>,
                                 view.first.data(), view.first.size(),
                                 view.second.data(), view.second.size()};
            }
    };

    /* Implement port.hpp connection specific functions */
    inline std::optional<InputView> InputPort::reserve_input_view(std::size_t count) {
        auto* connection = get_connection();
        if (connection == nullptr) {
            throw std::logic_error("Input port is unwired");
        }
        return connection->reserve_input_view(count);
    }

    inline std::optional<OutputView> OutputPort::reserve_output_view(std::size_t count) {
        auto* connection = get_connection();
        if (connection == nullptr) {
            throw std::logic_error("Output port is unwired");
        }
        return connection->reserve_output_view(count);
    }

    inline void OutputPort::write_commit() {
        auto* connection = get_connection();
        if (connection == nullptr) {
            throw std::logic_error("Output port is unwired");
        }
        connection->write_commit();
    }

    inline void InputPort::read_release() {
        auto* connection = get_connection();
        if (connection == nullptr) {
            throw std::logic_error("Input port is unwired");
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

    inline void InputPort::cancel_buffer_read() {
        auto* connection = get_connection();

        if (connection == nullptr) {
            throw std::logic_error("Input port is unwired");
        }

        connection->cancel_buffer_read();
    }

    inline void OutputPort::cancel_buffer_write() {
        auto* connection = get_connection();

        if (connection == nullptr) {
            throw std::logic_error("Output port is unwired");
        }

        connection->cancel_buffer_write();
    }

}   /* namespace spf */
