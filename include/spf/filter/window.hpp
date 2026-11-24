/**
 * @file    window.hpp
 * @author  Hunter Mills
 * @date    Nov 2026
 * @brief   Helper functinos to design different filter window types.
 */

#pragma once

#include <cmath>
#include <vector>
#include <algorithm>
#include <numbers>
#include "spf/core/types/type_traits.hpp"

namespace spf {
    namespace filter {

        enum class WindowType {
            Bartlett,
            Blackman,
            Hamming,
            Hanning
        };

        template<typename T>
        std::vector<T> calculate_bartlett(std::size_t n_taps) {
            if (n_taps == 0) return {};
            if (n_taps == 1) return {T{1}};

            std::vector<T> win;

            for (int i = 0; i < n_taps; i++) {
                T samp = 1 - 2* std::abs(static_cast<double>(i) -
                    static_cast<double>(n_taps-1)/2) / (static_cast<double>(n_taps-1));

                win.push_back(samp);
            }
            return win;
        }

        template<typename T>
        std::vector<T> calculate_blackman(std::size_t n_taps) {
            if (n_taps == 0) return {};
            if (n_taps == 1) return {T{1}};

            std::vector<T> win;
            auto pi = std::numbers::pi;

            for (int i = 0; i < n_taps; i++) {
                T samp = 0.42 - 0.5*std::cos(2*pi*i / (n_taps-1)) + 0.08*std::cos(4*pi*i / (n_taps-1));
                win.push_back(samp);
            }
            return win;
        }

        template<typename T>
        std::vector<T> calculate_hamming(std::size_t n_taps) {
            if (n_taps == 0) return {};
            if (n_taps == 1) return {T{1}};

            std::vector<T> win;
            auto pi = std::numbers::pi;

            for (int i = 0; i < n_taps; i++) {
                T samp = 0.54 - 0.46*std::cos(2*pi*i / (n_taps-1));
                win.push_back(samp);
            }
            return win;
        }

        template<typename T>
        std::vector<T> calculate_hanning(std::size_t n_taps) {
            if (n_taps == 0) return {};
            if (n_taps == 1) return {T{1}};

            std::vector<T> win;
            auto pi = std::numbers::pi;

            for (int i = 0; i < n_taps; i++) {
                T samp = 0.5 * (1 - std::cos(2*pi*i / (n_taps-1)));
                win.push_back(samp);
            }
            return win;
        }

    }   /* namespace filter */
}   /* namespace spf */
