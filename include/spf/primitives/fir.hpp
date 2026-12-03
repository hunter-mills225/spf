/**
 * @file    fir.hpp
 * @author  Hunter Mills
 * @date    Nov 2026
 * @brief   Primitive FIR filter to drop into Block
 */

#pragma once

#include <algorithm>
#include <cstddef>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

namespace spf::primitives {

    template <typename T, typename C = T>
    class Fir {
        public:
            Fir(std::vector<C> taps) :
                taps_(std::move(taps)),
                delay_line_(taps_.size()) {
                    if (taps_.empty())
                        throw std::invalid_argument("FIR filter requires at least one tap");
                }

            void reset() {
                std::fill(delay_line_.begin(), delay_line_.end(), T{});
                idx_ = 0;
                tail_remaining_ = 0;
            }

            void set_taps(std::vector<C> taps) {
                if (taps.empty())
                    throw std::invalid_argument("FIR filter requires at least one tap");

                std::vector<T> delay_line(taps.size());
                taps_ = std::move(taps);
                delay_line_ = std::move(delay_line);
                reset();
            }

            T get_next(T x) {
                tail_remaining_ = taps_.size() - 1;
                return convolve(x);
            }

            std::vector<T> filter(std::span<const T> x) {
                std::vector<T> y(x.size());
                filter(x, y);
                return y;
            }

            void filter(std::span<const T> x, std::span<T> y) {
                if (y.size() < x.size())
                    throw std::invalid_argument("Insufficient FIR output space");

                for (std::size_t i = 0; i < x.size(); i++)
                    y[i] = get_next(x[i]);
            }

            std::vector<T> drain() {
                std::vector<T> y(tail_remaining_);
                drain(y);
                return y;
            }

            std::size_t drain(std::span<T> y) {
                std::size_t nsamp = std::min(y.size(), tail_remaining_);

                for (std::size_t i = 0; i < nsamp; i++)
                    y[i] = convolve(T{});
                tail_remaining_ -= nsamp;

                return nsamp;
            }

            std::size_t ntaps() const { return taps_.size(); }

            std::size_t tail_remaining() const { return tail_remaining_; }

        private:
            std::vector<C> taps_;
            std::vector<T> delay_line_;
            std::size_t idx_ = 0;
            std::size_t tail_remaining_ = 0;

            T convolve(T x) {
                delay_line_[idx_] = x;

                T acc{};
                std::size_t pos = idx_;

                for (std::size_t j = 0; j < taps_.size(); j++) {
                    acc += taps_[j] * delay_line_[pos];
                    pos = (pos == 0) ? delay_line_.size() - 1 : pos - 1;
                }
                idx_ = (idx_ + 1 == delay_line_.size()) ? 0 : idx_ + 1;

                return acc;
            }
    };
}
