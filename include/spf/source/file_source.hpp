/**
 * @file    file_source.hpp
 * @author  Hunter Mills
 * @date    Nov 2026
 * @brief   Source block to read a file and stream content downstream.
 */

#pragma once

#include <algorithm>
#include <iostream>
#include <fstream>
#include <filesystem>
#include <stdexcept>
#include <vector>
#include "../core/block.hpp"
#include "../core/types/type_traits.hpp"
#include "../core/connection.hpp"

namespace spf {

    template <typename T>
    class FileSource : public Block {
        public:
            /* Continuous sinusiodal generator */
            explicit FileSource(std::string name, std::string fname) :
                Block({}, {spf::OutputPort(spf::sample_format_v<T>, "out", 32)},
                std::move(name)),
                fname_(fname),
                ifile_(fname, std::ios::binary) {
                    if (!ifile_)
                        throw std::invalid_argument("FileSource: Could not open " + fname_);

                    const auto bytes = std::filesystem::file_size(fname);

                    if (bytes % sizeof(T) != 0) {
                        throw std::invalid_argument("FileSource: file ends with a partial sample");
                    }

                    remaining_samples_ = bytes / sizeof(T);
                }

            ProcessResult process(std::span<const InputView> inputs,
                                  std::span<const OutputView> outputs) override {
                if (!inputs.empty() || outputs.size() != 1) {
                    return {ProcessStatus::Error, 0, 0};
                }

                const auto output = cast_output_view<T>(outputs[0]);
                const auto count = output.size();
                if (count == 0 || count > remaining_samples_)
                    return {ProcessStatus::Error, 0, 0};

                /* Read file */
                for (std::size_t i = 0; i < count; ++i) {
                    if (!ifile_.read(reinterpret_cast<char*>(&output[i]), sizeof(T)))
                        return {ProcessStatus::Error, 0, 0};
                }

                remaining_samples_ -= count;
                return {ProcessStatus::Success, 0, count};
            }

            WorkRequest plan_work() override {
                if (remaining_samples_ == 0) {
                    return {WorkStatus::Finished, 0, 0};
                }

                OutputPort& out_port = output_port(0);
                auto* out_conn = dynamic_cast<Connection<T>*>(out_port.get_connection());
                if (out_conn == nullptr) {
                    throw std::logic_error("FileSource requires a matching output connection");
                }

                const auto count = std::min(remaining_samples_, transfer_size_);
                if (out_conn->get_buffer_free_space() < count) {
                    return {WorkStatus::Waiting, 0, 0};
                }

                return {WorkStatus::Ready, 0, count};
            }

        private:
            std::string fname_;
            std::ifstream ifile_;
            std::size_t remaining_samples_;
            std::size_t transfer_size_ = 32;
    };
}
