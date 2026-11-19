/**
 * @file    metadata.hpp
 * @author  Hunter Mills
 * @date    Nov 2026
 * @brief   Define the metadata structure
 */

#pragma once

#include <utility>
#include <optional>
#include <chrono>

namespace spf {
    struct StreamMetadata {
        std::optional<std::chrono::nanoseconds> first_sample_time;
        double center_frequency_hz = 0.0;
        double sample_rate_hz = 0.0;
        bool discontinuity = false;
        std::size_t first_sample_index;
        std::size_t sample_count;
    };
}   /* namespace spf */
