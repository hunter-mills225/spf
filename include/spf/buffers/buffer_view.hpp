/**
 * @file    buffer_view.hpp
 * @author  Hunter Mills
 * @date    Nov 2026
 * @brief   Struct declarations and helper funtion for passing lists of arbitrary vectors into
 *          process()
 */

#pragma once

#include "../core/types/data_types.hpp"
#include "../core/types/type_traits.hpp"
#include "../buffers/ring_buffer.hpp"

namespace spf {

    struct InputView {
        SampleFormat format;
        const void* first;
        std::size_t first_count;
        const void* second;
        std::size_t second_count;
    };

    struct OutputView {
        SampleFormat format;
        void* first;
        std::size_t first_count;
        void* second;
        std::size_t second_count;
    };

    template <typename T>
    BufferView<const T> cast_input_view(const InputView& view) {
        static_assert(is_supported_sample_v<T>, "Unsupported sample type");

        if (view.format != sample_format_v<T>) {
            throw std::logic_error("Requested sample type does not match input format");
        }

        return {
            std::span<const T>(static_cast<const T*>(view.first), view.first_count),
            std::span<const T>(static_cast<const T*>(view.second), view.second_count),
            true
        };
    }

    template <typename T>
    BufferView<T> cast_output_view(const OutputView& view) {
        static_assert(is_supported_sample_v<T>, "Unsupported sample type");

        if (view.format != sample_format_v<T>) {
            throw std::logic_error("Requested sample type does not match output format");
        }

        return {
            std::span<T>(static_cast<T*>(view.first), view.first_count),
            std::span<T>(static_cast<T*>(view.second), view.second_count),
            true
        };
    }
}
