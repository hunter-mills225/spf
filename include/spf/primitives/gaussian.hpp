
/**
 * @file    gaussian.hpp
 * @author  Hunter Mills
 * @date    Nov 2026
 * @brief   Primitive for gaussian noise
 */

#pragma once

#include <cmath>
#include <cstddef>
#include <random>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <vector>
#include "spf/core/types/type_traits.hpp"

namespace spf::primitives {

    template <typename T>
    class Gaussian {
        public:
            explicit Gaussian(T mu, double var, unsigned int seed = std::random_device{}()) :
                seed_(seed),
                mu_(validate_mean(mu)),
                gen_(seed),
                normal_(0.0, standard_deviation(var))
                {}

            void reset() {
                gen_.seed(seed_);
                normal_.reset();
            }

            void set_seed(unsigned int seed) {
                seed_ = seed;
                reset();
            }

            void set_params(T mu, double var) {
                T mean = validate_mean(mu);
                double stddev = standard_deviation(var);

                mu_ = mean;
                normal_.param(std::normal_distribution<double>::param_type(0.0, stddev));
                normal_.reset();
            }

            T get_next() {
                if constexpr (is_complex) {
                    using Type = typename T::value_type;
                    return mu_ + T{static_cast<Type>(normal_(gen_)), static_cast<Type>(normal_(gen_))
                    };
                }
                else
                    return static_cast<T>(mu_ + normal_(gen_));
            }

            std::vector<T> get_samples(std::size_t nsamp) {
                std::vector<T> y(nsamp);
                get_samples(y);
                return y;
            }

            void get_samples(std::span<T> output) {
                for (std::size_t i = 0; i < output.size(); i++)
                    output[i] = get_next();
            }

        private:
            static constexpr bool is_complex = sample_format_v<T> == SampleFormat::complex64 ||
                                               sample_format_v<T> == SampleFormat::complex128;

            static_assert(std::is_floating_point_v<T> || is_complex,
                          "Gaussian requires a floating-point or complex floating-point type");

            unsigned int seed_;
            T mu_;
            std::mt19937 gen_;
            std::normal_distribution<double> normal_;

            static T validate_mean(T mu) {
                if constexpr (is_complex) {
                    if (!std::isfinite(mu.real()) || !std::isfinite(mu.imag()))
                        throw std::invalid_argument("Gaussian requires a finite mean");
                }
                else {
                    if (!std::isfinite(mu))
                        throw std::invalid_argument("Gaussian requires a finite mean");
                }

                return mu;
            }

            static double standard_deviation(double variance) {
                if (!std::isfinite(variance) || variance <= 0.0)
                    throw std::invalid_argument("Gaussian requires a finite, positive variance");

                double stddev = std::sqrt(variance);

                return is_complex ? stddev / std::sqrt(2.0) : stddev;
            }
    };
}
