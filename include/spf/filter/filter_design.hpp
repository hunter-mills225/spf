/**
 * @file    filter_design.hpp
 * @author  Hunter Mills
 * @date    Nov 2026
 * @brief   Helper functinos to design different filter types.
 */

#pragma once

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstddef>
#include <limits>
#include <numbers>
#include <numeric>
#include <stdexcept>
#include <vector>
#include <unsupported/Eigen/FFT>
#include "window.hpp"

namespace spf {
    namespace filter {

        /* Estimates FIR n_taps as ceil(K / ((fstop - fpass) / fs)) + 1. */
        inline double window_transition_k(WindowType window) {
            switch (window) {
                case WindowType::Bartlett: return 3.05;
                case WindowType::Blackman: return 5.5;
                case WindowType::Hamming: return 3.3;
                case WindowType::Hanning: return 3.1;
            }
            throw std::invalid_argument("SPF: Unknown window type");
        }

        struct FIRSpecs {
            double fs;
            double fpass;
            double fstop;
            double passband_ripple_db;
            double stopband_attenuation_db;
        };

        struct FIRDesign {
            std::vector<double> taps;
            double measured_ripple_db;
            double measured_attenuation_db;
        };

        namespace detail {

            inline constexpr std::size_t max_lowpass_taps = 1024;

            inline void validate_lowpass_band_edges(const FIRSpecs& specs) {
                if (!std::isfinite(specs.fs) ||
                    !(0.0 < specs.fpass && specs.fpass < specs.fstop && specs.fstop < specs.fs / 2.0)) {
                    throw std::invalid_argument("SPF: Low-pass design requires 0 < fpass < fstop < fs / 2");
                }
            }

            inline FIRDesign measure_lowpass_candidate(const FIRSpecs& specs, WindowType window,
                                                       std::size_t n_taps, Eigen::FFT<double>& fft) {
                FIRDesign design;
                auto& taps = design.taps;
                switch (window) {
                    case WindowType::Bartlett:
                        taps = calculate_bartlett<double>(n_taps);
                        break;
                    case WindowType::Blackman:
                        taps = calculate_blackman<double>(n_taps);
                        break;
                    case WindowType::Hamming:
                        taps = calculate_hamming<double>(n_taps);
                        break;
                    case WindowType::Hanning:
                        taps = calculate_hanning<double>(n_taps);
                        break;
                    default:
                        throw std::invalid_argument("SPF: Unknown window type");
                }

                /* The cutoff is halfway between the band edges. Center the sinc on the window. */
                const double twice_cutoff = (specs.fpass + specs.fstop) / specs.fs;
                const double center = (n_taps - 1) / 2.0;
                for (std::size_t i = 0; i < n_taps; ++i) {
                    const double m = static_cast<double>(i) - center;
                    const double phase = std::numbers::pi * m;
                    taps[i] *= m == 0.0 ? twice_cutoff : std::sin(twice_cutoff * phase) / phase;
                }

                const double dc_gain = std::accumulate(taps.begin(), taps.end(), 0.0);
                if (dc_gain == 0.0 || !std::isfinite(dc_gain)) {
                    throw std::runtime_error("SPF: Low-pass taps cannot be normalized to unity DC gain");
                }
                for (double& tap : taps) {
                    tap /= dc_gain;
                }

                constexpr std::size_t nfft = 8192;
                std::vector<double> padded_taps = taps;
                padded_taps.resize(nfft);
                std::vector<std::complex<double>> spectrum;
                fft.fwd(spectrum, padded_taps);

                double max_stop = 0.0;
                double max_pass = 0.0;
                double min_pass = std::numeric_limits<double>::infinity();
                for (std::size_t k = 0; k <= nfft / 2; ++k) {
                    const double frequency = (static_cast<double>(k) / nfft) * specs.fs;
                    const double magnitude = std::abs(spectrum[k]);
                    if (frequency <= specs.fpass) {
                        max_pass = std::max(max_pass, magnitude);
                        min_pass = std::min(min_pass, magnitude);
                    } else if (frequency >= specs.fstop) {
                        max_stop = std::max(max_stop, magnitude);
                    }
                }
                design.measured_attenuation_db = -20.0 * std::log10(max_stop);
                design.measured_ripple_db = 20.0 * std::log10(max_pass / min_pass);
                return design;
            }

        }   /* namespace detail */

        /* Design exactly n_taps and report the measured response. */
        inline FIRDesign design_lowpass(const FIRSpecs& specs, WindowType window, std::size_t n_taps) {
            detail::validate_lowpass_band_edges(specs);
            if (n_taps == 0 || n_taps > detail::max_lowpass_taps) {
                throw std::invalid_argument("SPF: Low-pass tap count must be between 1 and 1024");
            }
            Eigen::FFT<double> fft;
            return detail::measure_lowpass_candidate(specs, window, n_taps, fft);
        }

        /* Search from the estimated length through the tap cap for a design that meets specs. */
        inline FIRDesign design_lowpass(const FIRSpecs& specs, WindowType window) {
            detail::validate_lowpass_band_edges(specs);
            if (!std::isfinite(specs.passband_ripple_db) || specs.passband_ripple_db < 0.0 ||
                !std::isfinite(specs.stopband_attenuation_db) || specs.stopband_attenuation_db < 0.0) {
                throw std::invalid_argument("SPF: Low-pass dB targets must be finite and nonnegative");
            }

            const double transition_width = (specs.fstop - specs.fpass) / specs.fs;
            const double estimate = std::ceil(window_transition_k(window) / transition_width) + 1.0;
            const auto first_count = static_cast<std::size_t>(
                std::min(estimate, static_cast<double>(detail::max_lowpass_taps)));

            Eigen::FFT<double> fft;
            for (std::size_t n_taps = first_count; n_taps <= detail::max_lowpass_taps; ++n_taps) {
                FIRDesign design = detail::measure_lowpass_candidate(specs, window, n_taps, fft);
                if (design.measured_attenuation_db >= specs.stopband_attenuation_db &&
                    design.measured_ripple_db <= specs.passband_ripple_db) {
                    return design;
                }
            }
            throw std::runtime_error("SPF: Low-pass design did not meet specs within the 1024-tap limit");
        }

    }   /* namespace filter */
}   /* namespace spf */
