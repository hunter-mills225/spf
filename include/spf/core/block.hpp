
/**
 * @file    block.hpp
 * @author  Hunter Mills
 * @date    Nov 2026
 * @brief   Parent class for all processing blocks
 */

#pragma once

#include <vector>
#include <string>
#include <cstddef>
#include <utility>

#include "ports.hpp"
#include "spf/buffers/ring_buffer.hpp"
#include "types/data_types.hpp"
#include "../buffers/buffer_view.hpp"

namespace spf {

    enum class WorkStatus {
        Ready,
        Waiting,
        Finished
    };

    struct WorkRequest {
        WorkStatus status;
        std::size_t input_count;
        std::size_t output_count;
        std::vector<std::size_t> input_counts{}; // Empty uses input_count for every port.
    };

    enum class ProcessStatus {
        Success,
        InsufficientInput,
        InsufficientOutputSpace,
        Finished,
        Error,
        Stalled
    };

    struct ProcessResult {
        ProcessStatus status;
        std::size_t consumed;
        std::size_t produced;
    };

    class Block {
    protected:
        Block(std::vector<InputPort> input_ports, std::vector<OutputPort> output_ports,
            std::string name) :
                input_ports_(std::move(input_ports)), output_ports_(std::move(output_ports)),
                name_(name) {}

    public:
        virtual ~Block() = default;

        /* Return number of input ports */
        std::size_t get_in_ports() const noexcept {
            return input_ports_.size();
        }

        /* Return number of output ports */
        std::size_t get_out_ports() const noexcept {
            return output_ports_.size();
        }

        /* Return input port at index */
        InputPort& input_port(std::size_t port) {
            return input_ports_.at(port);
        }

        const InputPort& input_port(std::size_t port) const {
            return input_ports_.at(port);
        }

        /* Return output port at index */
        OutputPort& output_port(std::size_t port) {
            return output_ports_.at(port);
        }

        const OutputPort& output_port(std::size_t port) const {
            return output_ports_.at(port);
        }

        /* If there is metadata, it must be updated when a buffer commit happens */
        virtual ProcessResult process(std::span<const InputView> inputs,
                                      std::span<const OutputView> outputs) = 0;

        std::string get_name() { return name_; }

        void set_output_port_done(std::size_t port) {
            OutputPort& p = output_port(port);
            p.set_done(true);
        }

        virtual WorkRequest plan_work() = 0;

        bool get_output_port_done(std::size_t port) {
            OutputPort& p = output_port(port);
            return p.get_writes_done();
        }

    private:
        std::vector<InputPort> input_ports_;
        std::vector<OutputPort> output_ports_;
        std::string name_;
    };

} /* namespace spf */
