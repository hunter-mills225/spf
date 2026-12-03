/**
 * @file    nco.hpp
 * @author  Hunter Mills
 * @date    Nov 2026
 * @brief   Numerically Controlled Oscillator
 */

#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <span>
#include <stdexcept>
#include <vector>
#include "spf/core/types/type_traits.hpp"

namespace spf::primitives {

    struct NCOConfig {
        double fs;
        double f;
        double chirp_rate;
        double phi = 0.0;
        double amp = 1.0;
    };

    template <typename T>
    class Nco {
        public:
            Nco(NCOConfig config) :
                fs_(config.fs),
                f_(config.f),
                amp_(config.amp),
                phi_(config.phi),
                chirp_rate_(config.chirp_rate) {
                    clear();
                    generate_wfm();
                }

            void clear() {
                wf_ = static_cast<std::uint32_t>(std::llround(f_ / fs_ * PHASE_SCALE));
                wc_ = static_cast<std::uint32_t>(std::llround(chirp_rate_ / (fs_ * fs_) * PHASE_SCALE));
                phase_ = static_cast<std::uint32_t>(std::llround(phi_ / (2.0 * std::numbers::pi) * PHASE_SCALE));
            }

            void set_nco_config(NCOConfig config) {
                fs_ = config.fs;
                f_ = config.f;
                amp_ = config.amp;
                phi_ = config.phi;
                chirp_rate_ = config.chirp_rate;
                clear();
                generate_wfm();
            }

            T get_next() {
                std::size_t idx = static_cast<std::size_t>(phase_ >> (PHASE_BITS-LUT_BITS));
                T samp = wfm_[idx];
                phase_ += wf_;
                wf_ += wc_;
                return samp;
            }

            std::vector<T> get_samples(std::size_t nsamp) {
                std::vector<T> vec(nsamp);
                for (std::size_t i = 0; i < nsamp; i++)
                    vec[i] = get_next();
                return vec;
            }

        private:
            static constexpr std::size_t LUT_BITS = 12;
            static constexpr std::size_t LUT_SIZE = std::size_t{1} << LUT_BITS;
            static constexpr std::size_t LUT_MASK = LUT_SIZE - 1;
            static constexpr std::size_t PHASE_BITS = 32;
            static constexpr uint64_t PHASE_SCALE = uint64_t{1} << PHASE_BITS;

            double fs_;
            double f_;
            double amp_;
            double phi_;
            double chirp_rate_;
            std::uint32_t wf_;
            std::uint32_t wc_;
            std::uint32_t phase_;
            std::array<T, LUT_SIZE> wfm_;

            void generate_wfm() {
                for (std::size_t i = 0; i < LUT_SIZE; i++) {
                    const double t = static_cast<double>(i) / LUT_SIZE;
                    const double phase = 2.0 * std::numbers::pi * t;

                    if constexpr (spf::sample_format_v<T> == spf::SampleFormat::complex64 ||
                        spf::sample_format_v<T> == spf::SampleFormat::complex128) {
                            using Scalar = typename T::value_type;

                            wfm_[i] = T{
                                static_cast<Scalar>(amp_ * std::cos(phase)),
                                static_cast<Scalar>(amp_ * std::sin(phase))
                            };
                        }
                    else
                        wfm_[i] = static_cast<T>(amp_ * std::cos(phase));
                }
            }
    };
}
