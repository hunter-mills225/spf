/**
 * @file    gaussian_noise.hpp
 * @author  Hunter Mills
 * @date    Nov 2026
 * @brief   Source block to create a stream of Gaussian noise.
 */

#pragma once

#include <algorithm>
#include <cstddef>
#include <optional>
#include <random>
#include <span>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include "spf/buffers/buffer_view.hpp"
#include "spf/core/block.hpp"
#include "spf/core/connection.hpp"
#include "spf/primitives/gaussian.hpp"

namespace spf {

    template <typename T>
    class GaussianNoise : public Block {
        public:
            /* An omitted sample count generates continuously.
             * mu is per component. For complex samples, var is split equally between I and Q.
             */
            explicit GaussianNoise(std::string name, float mu, float var,
                std::optional<std::size_t> nsamp = std::nullopt,
                unsigned int seed = std::random_device{}()) :
                    Block({}, {spf::OutputPort(spf::sample_format_v<T>, "out", 1024)},
                    std::move(name)),
                    gaussian_(make_mean(mu), var, seed),
                    remaining_samples_(nsamp.value_or(0)),
                    continuous_(!nsamp.has_value())
                    {}

            ProcessResult process(std::span<const InputView> inputs,
                                  std::span<const OutputView> outputs) override {
                if (!inputs.empty() || outputs.size() != 1) {
                    return {ProcessStatus::Error, 0, 0};
                }

                const auto output = cast_output_view<T>(outputs[0]);
                const auto count = output.size();
                if (count == 0 || (!continuous_ && count > remaining_samples_)) {
                    return {ProcessStatus::Error, 0, 0};
                }

                for (std::size_t i = 0; i < count; ++i)
                    output[i] = static_cast<T>(gaussian_.get_next());

                if (!continuous_) {
                    remaining_samples_ -= count;
                }
                return {ProcessStatus::Success, 0, count};
            }

            WorkRequest plan_work() override {
                if (!continuous_ && remaining_samples_ == 0) {
                    return {WorkStatus::Finished, 0, 0};
                }

                OutputPort& out_port = output_port(0);
                auto* out_conn = dynamic_cast<Connection<T>*>(out_port.get_connection());
                if (out_conn == nullptr) {
                    throw std::logic_error("GaussianNoise requires a matching output connection");
                }

                const auto count = continuous_ ? transfer_size_ : std::min(remaining_samples_, transfer_size_);
                if (out_conn->get_buffer_free_space() < count) {
                    return {WorkStatus::Waiting, 0, 0};
                }

                return {WorkStatus::Ready, 0, count};
            }

        private:
            static constexpr bool is_complex = sample_format_v<T> == SampleFormat::complex64 ||
                                               sample_format_v<T> == SampleFormat::complex128;

            // Integer outputs still sample a real distribution before converting.
            using NoiseSample = std::conditional_t<std::is_integral_v<T>, double, T>;

            static NoiseSample make_mean(float mu) {
                if constexpr (is_complex)
                    return {mu, mu};
                else
                    return mu;
            }

            primitives::Gaussian<NoiseSample> gaussian_;
            std::size_t remaining_samples_ = 0;
            std::size_t transfer_size_ = 1024;
            bool continuous_;
    };
}
