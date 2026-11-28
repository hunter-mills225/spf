# SPF

SPF (Signal Processing Framework) is a C++20 library for building DSP flowgraphs in code. The current runner is single-threaded and supports typed connections backed by ring buffers. The library lives in [`include/spf/`](include/spf/), with a sine generator, a gain block, and a vector sink to get started.

## Build and test

You'll need a C++20 compiler, CMake 3.20 or later, and Eigen (`brew install eigen` on macOS). From the repository root:

```sh
./run_tests.sh
```

The script configures and builds SPF, then runs CTest. To run just the end-to-end waveform check, use `./run_tests.sh -R flow_graph_simple`.

## Examples

See the [examples README](examples/README.md) for the gain and FIR low-pass examples and the [time-domain viewer](examples/README.md#time-domain-viewer).

See the [architecture and block guide](docs/README.md) for the processing contract and how to test a new block.
