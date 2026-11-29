/**
 * @file    rolling_buffer.hpp
 * @author  Hunter Mills
 * @date    Nov 2026
 * @brief   Thread safe fixed-capacity buffer that keeps the most recent samples for plotting.
 *          When full, new samples overwrite the oldest ones.
 */

#pragma once

#include <cstdint>
#include <vector>
#include <stdexcept>
#include <mutex>

namespace spf {
    template <typename T>
    class RollingBuffer {
        private:
            std::size_t size_;
            std::vector<T> vec_;
            std::size_t idx_;
            std::size_t level_;
            std::uint64_t samples_written_ = 0;
            std::mutex lock_;

            void write_sample(const T& sample) {
                vec_[idx_] = sample;
                level_ = (level_ == size_) ? size_ : level_ + 1;
                idx_ = (idx_ == size_ - 1) ? 0 : idx_ + 1;
                ++samples_written_;
            }

        public:
            struct Snapshot {
                std::uint64_t first_sample;
                std::vector<T> samples;
            };

            RollingBuffer(std::size_t size) :
                size_(size),
                vec_(size_),
                idx_(0),
                level_(0) {
                    if (size_ == 0)
                        throw std::invalid_argument("RollingBuffer: Cannot have a size of 0" );
                }

            void rolling_buf_update(T samp) {
                std::lock_guard<std::mutex> lock(lock_);
                write_sample(samp);
            }

            void rolling_buf_update(std::vector<T> buf) {
                std::lock_guard<std::mutex> lock(lock_);
                for (const auto& sample : buf) {
                    write_sample(sample);
                }
            }

            std::vector<T> rolling_buf_get() { return rolling_buf_snapshot().samples; }

            Snapshot rolling_buf_snapshot() {
                std::lock_guard<std::mutex> lock(lock_);
                Snapshot snapshot{samples_written_ - level_, {}};
                snapshot.samples.reserve(level_);
                const std::size_t start = level_ == size_ ? idx_ : 0;

                for (std::size_t i = 0; i < level_; ++i) {
                    snapshot.samples.push_back(vec_[(start + i) % size_]);
                }
                return snapshot;
            }

            Snapshot rolling_buf_snapshot(std::size_t nsamp) {
                std::lock_guard<std::mutex> lock(lock_);
                Snapshot snapshot{samples_written_ - level_, {}};
                if (level_ < nsamp)
                    return snapshot;
                snapshot.samples.reserve(level_);
                const std::size_t start = level_ == size_ ? idx_ : 0;

                for (std::size_t i = 0; i < nsamp; ++i) {
                    snapshot.samples.push_back(vec_[(start + i) % size_]);
                }
                return snapshot;
            }

            void rolling_buf_clear() {
                std::lock_guard<std::mutex> lock(lock_);
                idx_ = 0;
                level_ = 0;
                samples_written_ = 0;
            }

            std::size_t rolling_buf_get_level() {
                std::lock_guard<std::mutex> lock(lock_);
                return level_;
            }
    };
}
