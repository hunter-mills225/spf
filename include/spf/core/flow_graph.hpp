/**
 * @file    flow_graph.hpp
 * @author  Hunter Mills
 * @date    Nov 2026
 * @brief   Owns processing blocks, connections and coordinates graph execution
 */

#pragma once

#include <cstddef>
#include <memory>
#include <vector>
#include <string>

#include "block.hpp"
#include "connection.hpp"
#include "ports.hpp"
#include "scheduler.hpp"

namespace spf {

    enum class FlowStatus {
        Success,
        BlockIsNull,
        BlockNotInGraph,
        BlockExists,
        PortAlreadyConnected
    };

    enum class BlockState {
        Active,
        Finished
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

            ProcessResult run() {
                std::vector<BlockState> states(blocks_.size(), BlockState::Active);
                std::size_t remaining = states.size();
                std::size_t consumed = 0;
                std::size_t produced = 0;

                while (remaining != 0) {
                    bool made_progress = false;
                    for (std::size_t i = 0; i < states.size(); ++i) {
                        auto& block = *blocks_[i];
                        if (states[i] == BlockState::Finished || !block.is_ready())
                            continue;

                        const auto result = block.process();
                        consumed += result.consumed;
                        produced += result.produced;
                        made_progress = made_progress || result.consumed != 0 || result.produced != 0;

                        if (result.status == ProcessStatus::Error)
                            return result;
                        if (result.status == ProcessStatus::Finished) {
                            states[i] = BlockState::Finished;
                            --remaining;
                            made_progress = true;
                            for (std::size_t port = 0; port < block.get_out_ports(); ++port)
                                block.set_output_port_done(port);
                        }
                    }

                    if (!made_progress)
                        return {ProcessStatus::Stalled, consumed, produced};
                }
                return {ProcessStatus::Success, consumed, produced};
            }
    };
}
