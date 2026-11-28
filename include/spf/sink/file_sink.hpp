/**
 * @file    file_sink.hpp
 * @author  Hunter Mills
 * @date    Nov 2026
 * @brief   Block that writes a sample stream to a file for post processing
 */

#pragma once

#include <fstream>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include "../core/block.hpp"
#include "../core/types/type_traits.hpp"
#include "../core/connection.hpp"

namespace spf {

    template <typename T>
    class FileSink : public Block {
        public:
            explicit FileSink(std::string name, std::string fname) :
                Block({spf::InputPort(spf::sample_format_v<T>, "in", 1024)}, {},
                std::move(name)),
                fname_(fname),
                ofile_(fname, std::ios::binary) {
                    if (!ofile_)
                        throw std::invalid_argument("FileSink: Could not open " + fname_);
                }

            ProcessResult process(std::span<const InputView> inputs,
                                    std::span<const OutputView> outputs) override {
                if (inputs.size() != 1 || outputs.size() != 0)
                    return {ProcessStatus::Error, 0, 0};

                const auto input = cast_input_view<T>(inputs[0]);
                const auto count = input.size();
                if (count == 0)
                    return {ProcessStatus::Error, 0, 0};

                if (!write_samples(input.first) || !write_samples(input.second))
                    return {ProcessStatus::Error, 0, 0};

                return {ProcessStatus::Success, count, 0};
            }

            WorkRequest plan_work() override {
                /* Derive the number of samples the block wants */
                InputPort& in_port = input_port(0);
                Connection<T>* in_conn = dynamic_cast<Connection<T>*>(in_port.get_connection());

                if (in_conn == nullptr)
                    throw std::logic_error("File Sink requires one input connection");

                const auto available = in_conn->get_buffer_level();
                const bool upstream_done = in_conn->get_upstream().get_writes_done();

                if (upstream_done && available == 0) {
                    ofile_.flush();
                    if (!ofile_)
                        throw std::ios_base::failure("FileSink: Could not flush " + fname_);
                    return {WorkStatus::Finished, 0, 0};
                }

                if (!upstream_done && available == 0) {
                    return {WorkStatus::Waiting, 0, 0};
                }

                return {WorkStatus::Ready, available, 0};
            }

        private:
            bool write_samples(std::span<const T> samples) {
                if (samples.empty())
                    return true;

                return static_cast<bool>(ofile_.write(reinterpret_cast<const char*>(samples.data()),
                                                     static_cast<std::streamsize>(samples.size_bytes())));
            }

            std::string fname_;
            std::ofstream ofile_;
    };
}
