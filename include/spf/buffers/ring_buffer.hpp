
/**
 * @file    ring_buffer.hpp
 * @author  Hunter Mills
 * @date    Nov 2026
 * @brief   Fixed-capacity circular buffer
 */

#pragma once

#include <cstddef>
#include <memory>
#include <span>
#include <bit>
#include <stdexcept>
#include <algorithm>
#include <atomic>

namespace spf {

    /* Samples are ordered first, then second. The second span holds any wraparound. */
    template <typename T>
    struct BufferView {
        std::span<T> first;
        std::span<T> second;
        bool valid = false;

        std::size_t size() const noexcept {
            return first.size() + second.size();
        }

        /* Precondition: the view is valid and i < size(). */
        T& operator[](std::size_t i) const noexcept {
            const auto first_size = first.size();
            return i < first_size ? first[i] : second[i - first_size];
        }
    };

    struct RingBufCommit {
        bool is_valid = false;
        std::size_t count = 0;
    };

    /* Fixed-capacity ring buffer for one producer thread and one consumer thread. */
    template <typename T>
    class RingBuffer {
        public:
            explicit RingBuffer(std::size_t capacity) {
                if (!std::has_single_bit(capacity))
                    throw std::invalid_argument("SPF: RingBuffer capacity must be power of 2");
                capacity_ = capacity;
                buffer_ = std::make_unique<T[]>(capacity);
            }

            RingBuffer(const RingBuffer&) = delete;
            RingBuffer& operator=(const RingBuffer&) = delete;

            /* Producer only. Returns an invalid view for zero count, insufficient
            space, or a pending write reservation. Fill both spans before commit. */
            BufferView<T> ring_reserve(std::size_t count) {
                BufferView<T> bview;

                if (count == 0 || count > ring_free_space() || write_commit_.is_valid)
                    return bview;

                const std::size_t start = wr_ptr_ & (capacity_ - 1);
                const std::size_t first_count = std::min(count, capacity_ - start);

                bview.first = std::span<T>(buffer_.get() + start, first_count);

                const std::size_t second_count = count - first_count;

                if (second_count > 0) {
                    bview.second = std::span<T>(buffer_.get(), second_count);
                }

                bview.valid = true;
                write_commit_.is_valid = true;
                write_commit_.count = count;
                return bview;
            }

            /* Consumer only. Returns an invalid view for zero count, insufficient
            committed samples, or a pending read reservation. */
            BufferView<const T> ring_read(std::size_t count) {
                BufferView<const T> bview;

                if (count == 0 || count > ring_available() || release_.is_valid)
                    return bview;

                const std::size_t start = rd_ptr_ & (capacity_ - 1);
                const std::size_t first_count = std::min(count, capacity_ - start);

                bview.first = std::span<const T>(buffer_.get() + start, first_count);

                const std::size_t second_count = count - first_count;

                if (second_count > 0) {
                    bview.second = std::span<const T>(buffer_.get(), second_count);
                }

                bview.valid = true;
                release_.is_valid = true;
                release_.count = count;
                return bview;
            }

            /* Consumer only. Number of committed samples available to read. */
            std::size_t ring_available() const noexcept {
                const std::size_t wr = wr_ptr_.load(std::memory_order_acquire);
                const std::size_t rd = rd_ptr_.load(std::memory_order_relaxed);

                return wr - rd;
            }

            /* Producer only. Number of slots free according to the published counters. */
            std::size_t ring_free_space() const noexcept {
                const std::size_t wr = wr_ptr_.load(std::memory_order_relaxed);
                const std::size_t rd = rd_ptr_.load(std::memory_order_acquire);

                return capacity_ - (wr - rd);
            }

            std::size_t ring_capacity() const noexcept { return capacity_; }

            /* Producer only. Publishes the entire reservation and ends use of both spans. */
            void ring_commit() {
                if (write_commit_.is_valid) {
                    const std::size_t wr = wr_ptr_.load(std::memory_order_acquire);
                    wr_ptr_.store(wr + write_commit_.count);
                    write_commit_.is_valid = false;
                }
            }

            /* Consumer only. Frees the entire reservation and ends use of both spans. */
            void ring_release() {
                if (release_.is_valid) {
                    const std::size_t rd = rd_ptr_.load(std::memory_order_acquire);
                    rd_ptr_.store(rd + release_.count);
                    release_.is_valid = false;
                }
            }

            void ring_write_cancel() { write_commit_.is_valid = false; }

            void ring_read_cancel() { release_.is_valid = false; }

        private:
            std::atomic<std::size_t> wr_ptr_{0};
            std::atomic<std::size_t> rd_ptr_{0};
            std::size_t capacity_ = 0;
            RingBufCommit write_commit_;
            RingBufCommit release_;

            std::unique_ptr<T[]> buffer_;
    };

} /* namespace spf */
