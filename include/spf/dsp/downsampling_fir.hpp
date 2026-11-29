/**
 * @file    fir_filter.hpp
 * @author  Hunter Mills
 * @date    Nov 2026
 * @brief   DSP Block to downsample the incoming singal by M
 */

#pragma once

#include <algorithm>
#include <cstddef>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>
#include "spf/buffers/buffer_view.hpp"
#include "spf/core/block.hpp"
#include "spf/core/connection.hpp"
#include "spf/dsp/fir_filter.hpp"
#include "spf/filter/filter_design.hpp"
#include "spf/filter/window.hpp"

namespace spf {

    template <typename T>
    class DownsamplingFir : public Block {
        public:
            explicit DownsamplingFir(std::string name, float fs, std::size_t m, float pb_fac = 0.8) :
                Block({spf::InputPort(spf::sample_format_v<T>, "in", 256)},
                    {spf::OutputPort(spf::sample_format_v<T>, "out", 256)},
                std::move(name)),
                fs_(fs),
                m_(m),
                lpf_("ds_lpf", make_taps(fs, m, pb_fac))
                {}

            ProcessResult process(std::span<const InputView> inputs,
                                  std::span<const OutputView> outputs) override {
                if (inputs.size() != 1 || outputs.size() != 1) {
                    return {ProcessStatus::Error, 0, 0};
                }

                const auto input = cast_input_view<T>(inputs[0]);
                const auto output = cast_output_view<T>(outputs[0]);
                const auto consumed = input.size();
                const auto produced = output.size();
                auto scratch_count = consumed;
                if (consumed == 0) {
                    if (produced == 0 || produced > output_count_for(lpf_.tail_remaining()))
                        return {ProcessStatus::Error, 0, 0};

                    /* Drain through the last tail sample this batch will publish */
                    scratch_count = first_output_offset() + (produced - 1) * m_ + 1;
                } else if (produced != output_count_for(consumed))
                    return {ProcessStatus::Error, 0, 0};

                /* Create scratch buffer */
                std::vector<T> scratch(scratch_count);
                const OutputView scratch_view {
                    spf::sample_format_v<T>,
                    scratch.data(), scratch.size(),
                    nullptr, 0
                };
                const auto fir_result = lpf_.process(inputs, std::span<const OutputView>{&scratch_view, 1});
                if (fir_result.status != ProcessStatus::Success)
                    return {ProcessStatus::Error, 0, 0};

                std::size_t written = 0;
                for (std::size_t i = 0; i < fir_result.produced; ++i) {
                    if (phase_ == 0)
                        output[written++] = scratch[i];
                    if (++phase_ == m_)
                        phase_ = 0;
                }

                return {ProcessStatus::Success, consumed, written};
            }

            WorkRequest plan_work() override {
                /* Derive the number of samples the block wants */
                InputPort& in_port = input_port(0);
                Connection<T>* in_conn = dynamic_cast<Connection<T>*>(in_port.get_connection());

                OutputPort& out_port = output_port(0);
                Connection<T>* out_conn = dynamic_cast<Connection<T>*>(out_port.get_connection());

                if (in_conn == nullptr || out_conn == nullptr) {
                    throw std::logic_error("Downsamping filter requires two matching connections");
                }

                const auto available = in_conn->get_buffer_level();
                const bool upstream_done = in_conn->get_upstream().get_writes_done();
                const auto output_free = out_conn->get_buffer_free_space();

                if (upstream_done && available == 0) {
                    const auto tail_outputs = output_count_for(lpf_.tail_remaining());
                    if (tail_outputs == 0)
                        return {WorkStatus::Finished, 0, 0};
                    if (output_free == 0)
                        return {WorkStatus::Waiting, 0, 0};
                    return {WorkStatus::Ready, 0, std::min(tail_outputs, output_free)};
                }

                if (!upstream_done && available < transfer_size_) {
                    return {WorkStatus::Waiting, 0, 0};
                }

                const auto count = std::min(available, transfer_size_);
                const auto output_count = output_count_for(count);
                if (output_free < output_count) {
                    return {WorkStatus::Waiting, 0, 0};
                }

                return {WorkStatus::Ready, count, output_count};
            }

        private:
            std::size_t first_output_offset() const {
                return (m_ - phase_) % m_;
            }

            std::size_t output_count_for(std::size_t count) const {
                const auto first = first_output_offset();
                return first < count ? 1 + (count - 1 - first) / m_ : 0;
            }

            std::vector<T> make_taps(float fs, std::size_t m, float pb_fac) {
                /* Error checking */
                if (m_ <= 1)
                    throw std::invalid_argument("SPF: Downsampling fir design requires m > 1");
                if (fs_ < 0)
                    throw std::invalid_argument("SPF: Downsampling fir design requires fs > 0");

                /* Create filter taps */
                float fstop = fs / (2*m_);
                float fpass = pb_fac * fstop;
                filter::FIRSpecs specs = {
                    fs_, fpass, fstop, 1, 80
                };
                filter::FIRDesign desgin = design_lowpass(specs, spf::filter::WindowType::Hanning);
                return std::vector<T>(desgin.taps.begin(), desgin.taps.end());
            }
            float fs_;
            std::size_t transfer_size_ = 256;
            std::size_t m_;
            spf::FirFilter<T> lpf_;
            std::size_t phase_ = 0;
    };
}
