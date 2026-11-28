/**
 * @file    flow_graph.hpp
 * @author  Hunter Mills
 * @date    Nov 2026
 * @brief   Owns processing blocks, connections and coordinates graph execution
 */

#pragma once

#include <atomic>
#include <cstddef>
#include <memory>
#include <optional>
#include <vector>
#include <string>

#include "block.hpp"
#include "connection.hpp"
#include "ports.hpp"
#include "scheduler.hpp"
#include "spf/buffers/buffer_view.hpp"

namespace spf {

    enum class FlowStatus {
        Success,
        BlockIsNull,
        BlockNotInGraph,
        BlockExists,
        PortAlreadyConnected
    };

    class FlowGraph {
        private:
            Scheduler scheduler_;
            std::vector<std::unique_ptr<Block>> blocks_;
            std::vector<std::unique_ptr<ConnectionBase>> connections_;
            std::string name_;

        public:
            FlowGraph() = default;

            FlowStatus add_block(std::unique_ptr<Block> blk) {
                /* Null check */
                if (!blk)
                    return FlowStatus::BlockIsNull;

                /* Check if block is already in flow grpah */
                Block* tmp_blk = get_block(blk->get_name());
                if (tmp_blk)
                    return FlowStatus::BlockExists;

                blocks_.push_back(std::move(blk));
                return FlowStatus::Success;
            }

            size_t get_num_blocks() { return blocks_.size(); }

            Block* get_block(std::string name) {
                for (int i = 0; i < get_num_blocks(); i++) {
                    if (blocks_[i]->get_name() == name)
                        return blocks_[i].get();
                }
                return NULL;
            }

            template <typename T>
            FlowStatus add_connection(std::string src, int src_port, std::string snk, int snk_port) {
                Block* source = get_block(src);
                if (!source)
                    return FlowStatus::BlockNotInGraph;
                OutputPort& src_output_port = source->output_port(src_port);

                Block* sink = get_block(snk);
                if (!sink)
                    return FlowStatus::BlockNotInGraph;
                InputPort& sink_input_port = sink->input_port(snk_port);

                if (src_output_port.is_connected() || sink_input_port.is_connected()) {
                    return FlowStatus::PortAlreadyConnected;
                }

                connections_.push_back(std::make_unique<Connection<T>>(sink_input_port,
                    src_output_port));
                return FlowStatus::Success;
            }

            ProcessResult run(const std::atomic<bool>* stop_requested = nullptr) {
                std::vector<WorkStatus> states(blocks_.size(), WorkStatus::Waiting);
                std::size_t remaining = states.size();
                std::size_t consumed = 0;
                std::size_t produced = 0;
                while (remaining != 0) {
                    bool made_progress = false;
                    for (std::size_t i = 0; i < states.size(); ++i) {
                        if (states[i] == WorkStatus::Finished)
                            continue;

                        auto& block = *blocks_[i];
                        const auto finish_block = [&] {
                            states[i] = WorkStatus::Finished;
                            --remaining;
                            made_progress = true;
                            for (std::size_t port = 0; port < block.get_out_ports(); ++port)
                                block.set_output_port_done(port);
                        };

                        // Stop the sources and let downstream blocks drain normally.
                        if (block.get_in_ports() == 0 && stop_requested &&
                            stop_requested->load(std::memory_order_relaxed)) {
                            finish_block();
                            continue;
                        }

                        const auto req = block.plan_work();
                        if (req.status == WorkStatus::Finished) {
                            finish_block();
                            continue;
                        }
                        if (req.status != WorkStatus::Ready)
                            continue;

                        if (!req.input_counts.empty() && req.input_counts.size() != block.get_in_ports()) {
                            return {ProcessStatus::Error, consumed, produced};
                        }
                        const auto input_count_for_port = [&](std::size_t port) {
                            return req.input_counts.empty() ? req.input_count : req.input_counts[port];
                        };

                        /* Allocate the view lists before taking any reservations. */
                        std::vector<InputView> inputs;
                        std::vector<OutputView> outputs;
                        inputs.reserve(block.get_in_ports());
                        outputs.reserve(block.get_out_ports());

                        const auto cancel_reservations = [&] {
                            if (req.output_count != 0) {
                                for (std::size_t port = 0; port < outputs.size(); ++port)
                                    block.output_port(port).cancel_buffer_write();
                            }
                            for (std::size_t port = 0; port < inputs.size(); ++port) {
                                if (input_count_for_port(port) != 0)
                                    block.input_port(port).cancel_buffer_read();
                            }
                        };

                        /* Read all input buffers */
                        std::size_t requested_input_samples = 0;
                        for (std::size_t port = 0; port < block.get_in_ports(); ++port) {
                            auto& input = block.input_port(port);
                            const auto count = input_count_for_port(port);
                            if (count == 0) {
                                inputs.push_back({input.get_format(), nullptr, 0, nullptr, 0});
                                continue;
                            }
                            const auto view = input.is_connected() ? input.reserve_input_view(count) : std::nullopt;
                            if (!view) {
                                cancel_reservations();
                                return {ProcessStatus::Error, consumed, produced};
                            }
                            inputs.push_back(*view);
                            requested_input_samples += count;
                        }

                        /* Reserve all output buffers */
                        for (std::size_t port = 0; port < block.get_out_ports(); port++) {
                            auto& output = block.output_port(port);
                            if (req.output_count == 0) {
                                outputs.push_back({output.get_format(), nullptr, 0, nullptr, 0});
                                continue;
                            }
                            const auto view = output.is_connected() ? output.reserve_output_view(req.output_count) : std::nullopt;
                            if (!view) {
                                cancel_reservations();
                                return {ProcessStatus::Error, consumed, produced};
                            }
                            outputs.push_back(*view);
                        }

                        /* Process */
                        ProcessResult result;
                        try {
                            result = block.process(inputs, outputs);
                        } catch (...) {
                            cancel_reservations();
                            throw;
                        }

                        /* Each port must complete the full reservation before advancing. */
                        if ((result.status != ProcessStatus::Success && result.status != ProcessStatus::Finished) ||
                            result.consumed != requested_input_samples ||
                            result.produced != req.output_count * outputs.size()) {
                            cancel_reservations();
                            return {ProcessStatus::Error, consumed, produced};
                        }

                        /* Release all input buffers */
                        for (std::size_t port = 0; port < inputs.size(); ++port) {
                            if (input_count_for_port(port) != 0)
                                block.input_port(port).read_release();
                        }

                        /* Commit all output buffers */
                        if (req.output_count != 0) {
                            for (std::size_t port = 0; port < outputs.size(); ++port)
                                block.output_port(port).write_commit();
                        }

                        /* Book keeping and scheduling */
                        consumed += result.consumed;
                        produced += result.produced;
                        made_progress = made_progress || result.consumed != 0 || result.produced != 0;

                        if (result.status == ProcessStatus::Finished)
                            finish_block();
                    }

                    if (!made_progress)
                        return {ProcessStatus::Stalled, consumed, produced};
                }
                return {ProcessStatus::Success, consumed, produced};
            }
    };
}
