/**
 * @file    sin_generator.hpp
 * @author  Hunter Mills
 * @date    Nov 2026
 * @brief   Source block to create a sinusiod.
 */

#pragma once

#include <vector>
#include <cmath>
#include <complex>
#include <numbers>
#include "../core/block.hpp"
#include "../core/types/type_traits.hpp"
#include "../core/connection.hpp"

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
                nsamp_(nsamp),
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

            ProcessResult write_buf(std::size_t len) {
                OutputPort& port = output_port(0);
                BufferView<T> buf = port.write_reserve<T>(len);
                if (buf.valid) {
                    for (int i = 0; i < len; i++) {
                        buf[i] = wfm_[idx_];
                        if (++idx_ == wfm_.size()) {
                            idx_ = 0;
                        }
                    }
                    port.write_commit<T>();
                    result_.consumed = 0;
                    result_.produced = len;
                    result_.status = spf::ProcessStatus::Success;
                    return result_;
                }
                result_.consumed = 0;
                result_.produced = 0;
                result_.status = spf::ProcessStatus::InsufficientOutputSpace;
                return result_;
            }

            ProcessResult process() {
                if (continuous_) {
                    return write_buf(transfer_size_);
                }

                if (nsamp_ == 0) {
                    OutputPort& port = output_port(0);
                    port.set_done(true);
                    return {ProcessStatus::Finished, 0, 0};
                }

                auto result = write_buf(std::min(nsamp_, transfer_size_));
                if (result.status == ProcessStatus::Success) {
                    nsamp_ -= result.produced;
                    if (nsamp_ == 0) {
                        result.status = ProcessStatus::Finished;
                    }
                }
                return result;
            }

            bool is_ready() {
                std::size_t batch_size;
                OutputPort& port = output_port(0);
                auto* connection = dynamic_cast<spf::Connection<T>*>(port.get_connection());
                if (continuous_)
                    batch_size = transfer_size_;
                else
                    batch_size = std::min(transfer_size_, nsamp_);
                return connection != nullptr && connection->get_buffer_free_space() >= batch_size;
            }

        private:
            float fs_;
            float fc_;
            float amp_;
            float phi_;
            std::size_t nsamp_ = 0;
            std::size_t idx_ = 0;
            std::vector<T> wfm_;
            spf::ProcessResult result_;
            std::size_t transfer_size_ = 1024;
            bool continuous_;
    };
}
