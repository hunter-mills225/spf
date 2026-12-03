# SPF

SPF (Signal Processing Framework) is a C++20 library for building DSP flowgraphs in code. The current runner is single-threaded and supports typed connections backed by ring buffers. Built-in blocks cover signal generation, file I/O, FIR filtering and decimation, throttling, and live time and frequency plots. [Library headers](include/spf/)

## Try the decimation demo

The demo mixes a 3 kHz tone with Gaussian noise and shows the spectrum before and after FIR decimation by 3. Both plots peak at ±3 kHz while the sample rate drops from 48 kS/s to 16 kS/s. [Example source](examples/plot_decimation.cpp)

![Spectrum of a noisy 3 kHz tone before and after decimation from 48 kS/s to 16 kS/s](docs/plot_decimation.png)

With a C++20 compiler, CMake 3.20 or later, Make, Eigen, and OpenGL available, run this from the repository root. The first plot build downloads GLFW, Dear ImGui, and ImPlot.

```sh
make -C examples run_plot_decimation
```

## Build and test

You'll need a C++20 compiler, CMake 3.20 or later, and Eigen (`brew install eigen` on macOS). From the repository root:

```sh
./run_tests.sh
```

The script configures and builds SPF, then runs CTest. To run just the end-to-end waveform check, use `./run_tests.sh -R flow_graph_simple`.

Run the FFT correctness test with `./run_tests.sh -R '^dsp\.fft$'`.

## FFT benchmark

Compare SPF and Eigen's forward and inverse complex FFTs in single and double precision in a Release build.

```sh
cmake -S . -B build/benchmarks -DCMAKE_BUILD_TYPE=Release -DSPF_BUILD_BENCHMARKS=ON
cmake --build build/benchmarks --config Release --target fft_benchmark
./build/benchmarks/fft_benchmark
```

The benchmark checks that SPF and Eigen agree before timing. It reuses FFT objects and output buffers and reports median nanoseconds per transform. An SPF/Eigen ratio above 1 means SPF took longer.

## Examples

See the examples guide for the gain and FIR low-pass demos and the time-domain viewer. [Examples guide](examples/README.md)

See the architecture guide for the block layout, processing contract, and flowgraph shutdown. [Architecture and block guide](docs/README.md)

## License

SPF is licensed under the GNU General Public License, version 3 only (`GPL-3.0-only`). [Full license text](LICENSE)
