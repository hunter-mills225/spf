/**
 * @file    type_traits.hpp
 * @author  Hunter Mills
 * @date    Nov 2026
 * @brief   Glue between the compile-time C++ types and the runtime enum.
 */

#pragma once

#include "sample_types.hpp"
#include "data_types.hpp"

namespace spf {

    template <typename T>
    struct sample_type_traits {
        static constexpr SampleFormat format = SampleFormat::unknown;
        static constexpr bool supported = false;
    };

    template <>
    struct sample_type_traits<float32> {
        static constexpr SampleFormat format = SampleFormat::float32;
        static constexpr bool supported = true;
    };

    template <>
    struct sample_type_traits<float64> {
        static constexpr SampleFormat format = SampleFormat::float64;
        static constexpr bool supported = true;
    };

    template <>
    struct sample_type_traits<complex64> {
        static constexpr SampleFormat format = SampleFormat::complex64;
        static constexpr bool supported = true;
    };

    template <>
    struct sample_type_traits<complex128> {
        static constexpr SampleFormat format = SampleFormat::complex128;
        static constexpr bool supported = true;
    };

    template <>
    struct sample_type_traits<int8> {
        static constexpr SampleFormat format = SampleFormat::int8;
        static constexpr bool supported = true;
    };

    template <>
    struct sample_type_traits<int16> {
        static constexpr SampleFormat format = SampleFormat::int16;
        static constexpr bool supported = true;
    };

    template <>
    struct sample_type_traits<int32> {
        static constexpr SampleFormat format = SampleFormat::int32;
        static constexpr bool supported = true;
    };

    template <>
    struct sample_type_traits<int64> {
        static constexpr SampleFormat format = SampleFormat::int64;
        static constexpr bool supported = true;
    };

    template <>
    struct sample_type_traits<uint8> {
        static constexpr SampleFormat format = SampleFormat::uint8;
        static constexpr bool supported = true;
    };

    template <>
    struct sample_type_traits<uint16> {
        static constexpr SampleFormat format = SampleFormat::uint16;
        static constexpr bool supported = true;
    };

    template <>
    struct sample_type_traits<uint32> {
        static constexpr SampleFormat format = SampleFormat::uint32;
        static constexpr bool supported = true;
    };

    template <>
    struct sample_type_traits<uint64> {
        static constexpr SampleFormat format = SampleFormat::uint64;
        static constexpr bool supported = true;
    };

    template <typename T>
    inline constexpr SampleFormat sample_format_v =
        sample_type_traits<std::remove_cv_t<T>>::format;

    template <typename T>
    inline constexpr bool is_supported_sample_v =
        sample_type_traits<std::remove_cv_t<T>>::supported;
}   /* namespace spf */
