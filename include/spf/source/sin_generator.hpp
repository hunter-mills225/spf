/**
 * @file    sin_generator.hpp
 * @author  Hunter Mills
 * @date    Nov 2026
 * @brief   Source block to create a sinusiod.
 */

#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include "spf/buffers/buffer_view.hpp"
#include "spf/core/block.hpp"
#include "spf/core/connection.hpp"
#include "spf/primitives/nco.hpp"

namespace spf {

    template <typename T>
    class SinGenerator : public Block {
        public:
            /* Continuous sinusiodal generator */
            explicit SinGenerator(std::string name, float fs, float fc, float amp, float phi) :
                Block({}, {spf::OutputPort(spf::sample_format_v<T>, "out", 1024)},
                std::move(name)),
                nco_(make_config(fs, fc, amp, phi)),
                continuous_(true) {}

            /* Sinusiodal generator that only generates nsamp samples */
            explicit SinGenerator(std::string name, float fs, float fc, float amp, float phi, std::size_t nsamp) :
                Block({}, {spf::OutputPort(spf::sample_format_v<T>, "out", 1024)},
                std::move(name)),
                nco_(make_config(fs, fc, amp, phi)),
                remaining_samples_(nsamp),
                continuous_(false) {}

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

                for (auto& sample : output.first)
                    sample = nco_.get_next();
                for (auto& sample : output.second)
                    sample = nco_.get_next();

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
            static primitives::NCOConfig make_config(float fs, float fc, float amp, float phi) {
                if (!std::isfinite(fs) || fs <= 0 || !std::isfinite(fc) || !std::isfinite(phi)) {
                    throw std::invalid_argument("SinGenerator requires a positive finite sample rate and finite frequency and phase");
                }
                return {.fs = fs, .f = fc, .chirp_rate = 0.0, .phi = phi, .amp = amp};
            }

            primitives::Nco<T> nco_;
            std::size_t remaining_samples_ = 0;
            std::size_t transfer_size_ = 1024;
            bool continuous_;
    };
}
