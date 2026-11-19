/**
 * @file    data_types.hpp
 * @author  Hunter Mills
 * @date    Nov 2026
 * @brief   SPF uses this enum to identify sample_types
 */

#pragma once

#include "sample_types.hpp"

namespace spf {
    enum class SampleFormat : uint8_t {
        unknown = 0,
        float32,
        float64,
        complex64,
        complex128,
        int8,
        int16,
        int32,
        int64,
        uint8,
        uint16,
        uint32,
        uint64
    };

    constexpr const char* to_string(SampleFormat format) noexcept {
        switch (format) {
            case SampleFormat::float32:     return "float32";
            case SampleFormat::float64:     return "float64";
            case SampleFormat::complex64:   return "complex64";
            case SampleFormat::complex128:  return "complex128";
            case SampleFormat::int8:        return "int8";
            case SampleFormat::int16:       return "int16";
            case SampleFormat::int32:       return "int32";
            case SampleFormat::int64:       return "int64";
            case SampleFormat::uint8:       return "uint8";
            case SampleFormat::uint16:      return "uint16";
            case SampleFormat::uint32:      return "uint32";
            case SampleFormat::uint64:      return "uint64";
            default:                        return "unknown";
        }
    }
}   /* namespace spf */
