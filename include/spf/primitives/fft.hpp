/**
 * @file    fft.hpp
 * @author  Hunter Mills
 * @date    Nov 2026
 * @brief   Primitive FFT iterative algorithm
 */

#pragma once

#include <algorithm>
#include <bit>
#include <cmath>
#include <complex>
#include <cstddef>
#include <numbers>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>
#include "spf/core/types/sample_types.hpp"

namespace spf::primitives {

    template <typename T>
    concept FftSample = std::is_same_v<T, complex64> || std::is_same_v<T, complex128>;

    template <FftSample T>
    class Fft {
        public:
            Fft(std::size_t N) :
                N_(N) {
                    if (!std::has_single_bit(N))
                        throw std::invalid_argument("FFT needs a power of 2 length");
                    calc_twiddle();
                    generate_permutations();
                }

            void set_size(std::size_t N) {
                if (!std::has_single_bit(N))
                    throw std::invalid_argument("FFT needs a power of 2 length");
                N_ = N;
                calc_twiddle();
                generate_permutations();
            }

            std::vector<T> forward(std::span<const T> x) {
                std::vector<T> y;
                y.resize(N_);
                forward(x, y);
                return y;
            }

            void forward(std::span<const T> x, std::span<T> y) { transform(x, y, true); }

            std::vector<T> reverse(std::span<const T> x) {
                std::vector<T> y;
                y.resize(N_);
                reverse(x, y);
                return y;
            }

            void reverse(std::span<const T> x, std::span<T> y) { transform(x, y, false); }

            void shift(std::span<T> x) {
                for (std::size_t i = 0; i < N_ / 2; i++)
                    std::swap(x[i], x[N_ / 2 + i]);
            }

            void shift(std::span<const T> x, std::span<T> y) {
                for (std::size_t i = 0; i < N_/2; i++)
                    y[i] = x[i+N_/2];
                for (std::size_t i = 0; i < N_/2; i++)
                    y[i+N_/2] = x[i];
            }

            std::size_t get_size() const { return N_; }

        private:
            std::size_t N_;
            std::vector<T> twiddle_;
            std::vector<std::size_t> permutation_;

            void transform(std::span<const T> x, std::span<T> y, bool fwd) {
                permute(x, y);

                std::size_t twiddle_stride = N_/2;

                /* Loop over the bufferfly stages */
                for (std::size_t stage = 0; stage < static_cast<std::size_t>(std::log2(N_)); stage++) {
                    /* uidx and lidx stride. Mask to calculate twiddle idx as well */
                    std::size_t mask = std::size_t{1} << stage;
                    for (std::size_t i = 0; i < N_; i++) {
                        if (!(i & mask)) {  /* Each stages index have a 0 at the stage bit */
                            std::size_t uidx = i;
                            std::size_t lidx = i + mask;
                            std::size_t tidx = (i % mask) * twiddle_stride;

                            T upper = y[uidx];
                            T temp;
                            if (fwd)
                                temp = twiddle_[tidx] * y[lidx];
                            else
                                temp = std::conj(twiddle_[tidx]) * y[lidx];

                            y[uidx] = upper + temp;
                            y[lidx] = upper - temp;
                        }
                    }
                    twiddle_stride /= 2;    /* Update the stride */
                }

                if (!fwd) {
                    for (std::size_t i = 0; i < N_; i++)
                        y[i] /= static_cast<typename T::value_type>(N_);
                }
            }

            void calc_twiddle() {
                twiddle_.resize(N_/2);

                for (std::size_t i = 0; i < N_/2; i++) {
                    double phase = -2*std::numbers::pi*i/N_;
                    twiddle_[i] = static_cast<T>(std::polar(1.0, phase));
                }
            }

            void generate_permutations() {
                permutation_.resize(N_);

                std::size_t i = 0;
                for (std::size_t n = 0; n < N_ - 1; n++) {
                    std::size_t m = N_ >> 1;

                    /* This is pretty much a backwards binary counter */
                    while (i & m) {
                        i ^= m;
                        m >>= 1;
                    }
                    i |= m;
                    permutation_[n+1] = i;
                }
            }

            void permute(std::span<const T> x, std::span<T> y) {
                if (x.size() != N_ || y.size() != N_)
                    throw std::logic_error("X size must be N_");
                for (std::size_t n = 0; n < N_; n++)
                    y[n] = x[permutation_[n]];
            }
    };
}
