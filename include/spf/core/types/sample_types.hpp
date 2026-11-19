/**
 * @file    sample_types.hpp
 * @author  Hunter Mills
 * @date    Nov 2026
 * @brief   Types of samples supported in SPF
 */

#pragma once

#include <complex.h>

namespace spf {
    using float32 = float;
    using float64 = double;

    using complex64 = std::complex<float>;      /* 32b I and Q */
    using complex128 = std::complex<double>;    /* 64b I and Q */

    using int8 = int8_t;
    using int16 = int16_t;
    using int32 = int32_t;
    using int64 = int64_t;

    using uint8  = uint8_t;
    using uint16 = uint16_t;
    using uint32 = uint32_t;
    using uint64 = uint64_t;
}   /* namespace spf */
