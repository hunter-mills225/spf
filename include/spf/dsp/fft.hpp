/**
 * @file    fft.hpp
 * @author  Hunter Mills
 * @date    Nov 2026
 * @brief   Streaming DSP Block
 */

#pragma once

#include <algorithm>
#include <bit>
#include <cstddef>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>
#include "spf/buffers/buffer_view.hpp"
#include "spf/core/block.hpp"
#include "spf/core/connection.hpp"
#include "spf/core/types/sample_types.hpp"
#include "spf/core/types/type_traits.hpp"
#include "spf/primitives/fft.hpp"

namespace spf {

    template <typename T, typename U = complex128>
        requires (is_supported_sample_v<T> && primitives::FftSample<U>)
    class Fft : public Block {
        public:
            explicit Fft(std::string name, std::size_t N) :
                Block({spf::InputPort(spf::sample_format_v<T>, "in", N)},
                    {spf::OutputPort(spf::sample_format_v<U>, "out", N)},
                std::move(name)),
                N_(N),
                fft_(N),
                fft_input_(N),
                fft_output_(N) {
                    if (!std::has_single_bit(N))
                        throw std::invalid_argument("FFT needs a power of 2 length");
                }

            ProcessResult process(std::span<const InputView> inputs,
                                  std::span<const OutputView> outputs) override {
                if (inputs.size() != 1 || outputs.size() != 1) {
                    return {ProcessStatus::Error, 0, 0};
                }

                const BufferView<const T> input = cast_input_view<T>(inputs[0]);
                const BufferView<U> output = cast_output_view<U>(outputs[0]);
                const std::size_t count = input.size();
                if (count == 0 || count > N_ || output.size() != N_)
                    return {ProcessStatus::Error, 0, 0};

                for (std::size_t i = 0; i < count; ++i)
                    fft_input_[i] = static_cast<U>(input[i]);
                std::fill(fft_input_.begin() + count, fft_input_.end(), U{});

                fft_.forward(fft_input_, fft_output_);

                for (std::size_t i = 0; i < N_; ++i)
                    output[i] = fft_output_[i];

                return {ProcessStatus::Success, count, N_};
            }

            WorkRequest plan_work() override {
                /* Derive the number of samples the block wants */
                InputPort& in_port = input_port(0);
                Connection<T>* in_conn = dynamic_cast<Connection<T>*>(in_port.get_connection());

                OutputPort& out_port = output_port(0);
                Connection<U>* out_conn = dynamic_cast<Connection<U>*>(out_port.get_connection());

                if (in_conn == nullptr || out_conn == nullptr) {
                    throw std::logic_error("FFT requires two matching connections");
                }

                const std::size_t available = in_conn->get_buffer_level();
                const bool upstream_done = in_conn->get_upstream().get_writes_done();

                if (upstream_done && available == 0) {
                    return {WorkStatus::Finished, 0, 0};
                }

                if (!upstream_done && available < N_) {
                    return {WorkStatus::Waiting, 0, 0};
                }

                const std::size_t count = std::min(available, N_);
                if (out_conn->get_buffer_free_space() < N_) {
                    return {WorkStatus::Waiting, 0, 0};
                }

                return {WorkStatus::Ready, count, N_};
            }

        private:
            std::size_t N_;
            spf::primitives::Fft<U> fft_;
            std::vector<U> fft_input_;
            std::vector<U> fft_output_;
    };
}
