/**
 * @file    sin_generator.hpp
 * @author  Hunter Mills
 * @date    Nov 2026
 * @brief   Source block to create a sinusiod.
 */

#pragma once

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstddef>
#include <numbers>
#include <span>
#include <stdexcept>
#include <vector>
#include "../core/block.hpp"
#include "../core/types/type_traits.hpp"
#include "../core/connection.hpp"
#include "spf/buffers/buffer_view.hpp"

namespace spf {

    template <typename T>
    class SinGenerator : public Block {
        public:
            /* Continuous sinusiodal generator */
            explicit SinGenerator(std::string name, float fs, float fc, float amp, float phi) :
                Block({}, {spf::OutputPort(spf::sample_format_v<T>, "out", 1024)},
                std::move(name)),
                fs_(fs),
                fc_(fc),
                amp_(amp),
                phi_(phi),
                continuous_(true) {
                    generate_wfm();
                }

            /* Sinusiodal generator that only generates nsamp samples */
            explicit SinGenerator(std::string name, float fs, float fc, float amp, float phi, std::size_t nsamp) :
                Block({}, {spf::OutputPort(spf::sample_format_v<T>, "out", 1024)},
                std::move(name)),
                fs_(fs),
                fc_(fc),
                amp_(amp),
                phi_(phi),
                remaining_samples_(nsamp),
                continuous_(false) {
                    generate_wfm();
                }

            void generate_wfm() {
                for (int i = 0; i < static_cast<int>(fs_); i++) {
                    const double t = static_cast<double>(i) / fs_;
                    const double phase = 2 * std::numbers::pi * t * fc_ + phi_;

                    if constexpr (spf::sample_format_v<T> == spf::SampleFormat::complex64 ||
                        spf::sample_format_v<T> == spf::SampleFormat::complex128) {
                            using Scalar = typename T::value_type;
                            wfm_.push_back(T{ static_cast<Scalar>(amp_ * std::cos(phase)),
                                static_cast<Scalar>(amp_ * std::sin(phase))});
                        }
                    else
                        wfm_.push_back(static_cast<T>(amp_ * std::cos(phase)));
                }
            }

            ProcessResult process(std::span<const InputView> inputs,
                                  std::span<const OutputView> outputs) override {
                if (!inputs.empty() || outputs.size() != 1) {
                    return {ProcessStatus::Error, 0, 0};
                }

                const auto output = cast_output_view<T>(outputs[0]);
                const auto count = output.size();
                if (count == 0 || wfm_.empty() || (!continuous_ && count > remaining_samples_)) {
                    return {ProcessStatus::Error, 0, 0};
                }

                for (std::size_t i = 0; i < count; ++i) {
                    output[i] = wfm_[idx_];
                    if (++idx_ == wfm_.size()) {
                        idx_ = 0;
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
                    throw std::logic_error("SinGenerator requires a matching output connection");
                }

                const auto count = continuous_ ? transfer_size_ : std::min(remaining_samples_, transfer_size_);
                if (out_conn->get_buffer_free_space() < count) {
                    return {WorkStatus::Waiting, 0, 0};
                }

                return {WorkStatus::Ready, 0, count};
            }

        private:
            float fs_;
            float fc_;
            float amp_;
            float phi_;
            std::size_t remaining_samples_ = 0;
            std::size_t idx_ = 0;
            std::vector<T> wfm_;
            std::size_t transfer_size_ = 1024;
            bool continuous_;
    };
}
