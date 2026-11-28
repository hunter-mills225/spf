/**
 * @file    gaussian_noise.hpp
 * @author  Hunter Mills
 * @date    Nov 2026
 * @brief   Source block to create a stream of gaussian noisse.
 */

#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <random>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include "../core/block.hpp"
#include "../core/types/type_traits.hpp"
#include "../core/connection.hpp"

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
                    gen_(seed),
                    normal_(mu, standard_deviation(var)),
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

                for (std::size_t i = 0; i < count; ++i) {
                    if constexpr (is_complex) {
                        using Scalar = typename T::value_type;
                        output[i] = T{static_cast<Scalar>(normal_(gen_)),
                                      static_cast<Scalar>(normal_(gen_))};
                    } else {
                        output[i] = static_cast<T>(normal_(gen_));
                    }
                }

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

            static double standard_deviation(double variance) {
                if (!std::isfinite(variance) || variance <= 0.0) {
                    throw std::invalid_argument("GaussianNoise requires a finite, positive variance");
                }
                const double component_variance = is_complex ? variance / 2.0 : variance;
                return std::sqrt(component_variance);
            }

            std::mt19937 gen_;
            std::normal_distribution<double> normal_;
            std::size_t remaining_samples_ = 0;
            std::size_t transfer_size_ = 1024;
            bool continuous_;
    };
}
