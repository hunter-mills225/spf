# SPF architecture and block guide

[`FlowGraph`](../include/spf/core/flow_graph.hpp) owns the blocks and connections. Blocks own their ports. A [`Connection<T>`](../include/spf/core/connection.hpp) connects one output port to one input port and owns the typed ring buffer between them. Ports borrow their connection. Block names are unique within a graph, and each port supports one connection.

The [`RingBuffer<T>`](../include/spf/buffers/ring_buffer.hpp) uses a fixed power-of-two capacity and supports one producer and one consumer. A reservation can wrap around the ring, so [`BufferView<T>`](../include/spf/buffers/ring_buffer.hpp) exposes two spans and provides `operator[]` across both. The scheduler passes one [`InputView` or `OutputView`](../include/spf/buffers/buffer_view.hpp) per port to the block. Use `cast_input_view<T>()` and `cast_output_view<T>()` to recover typed views over the same sample memory.

## What happens in a scheduler pass

1. `plan_work()` reports `Waiting`, `Ready`, or `Finished`. `Ready` requests an `input_count` per input port and an `output_count` per output port. A nonempty `input_counts` list overrides the shared input count with one count per port. A zero count gives that port an empty view. The planner can inspect input availability, output space, and upstream completion.
2. For `Ready`, `FlowGraph::run()` reserves the requested views and passes them to `process(inputs, outputs)` in port order. A zero count gives each port in that direction an empty view without reserving or advancing its buffer. An FIR can use this to emit its tail after the input is drained. The views are borrowed for this call.
3. After a successful full batch, the graph releases the inputs and commits the outputs. A failed reservation or batch cancels the pending views, leaving unread samples available and unfinished output unpublished. An exception from `process()` cancels the reservations and propagates to the caller.
4. When a block finishes, the graph closes its outputs for future writes and skips the block on later passes. Downstream blocks can still read the committed samples. The graph returns `Success` once all blocks finish, or `Stalled` when a full pass makes no progress with unfinished blocks remaining.

## Writing a block

- Derive from [`Block`](../include/spf/core/block.hpp) and pass its input ports, output ports, and instance name to the base constructor. A source has an empty input list, and a sink has an empty output list.
- In `plan_work()`, choose input and output counts that fit the connected buffers. Keep the planner free of side effects. If the block accepts short final batches, plan for the remaining samples after upstream closes.
- In `process()`, read and write the supplied views. Report `consumed` and `produced` as totals across the ports in each direction. The scheduler expects the full reservation on each port. All ports in the same direction share that direction's count.
- Once a finite source has emitted its last batch, its next plan can report `Finished`. A sink can report `Finished` once its input is closed and drained.

[`Gain<T>`](../include/spf/dsp/gain.hpp) is a small example of a block with both input and output. Its [unit test](../tests/gain_test.cpp) wires it directly and calls the two block methods. The [flowgraph waveform test](../tests/flow_graph_simple_test.cpp) checks the full `SinGenerator → Gain → VectorSink` chain, including a short final batch.
