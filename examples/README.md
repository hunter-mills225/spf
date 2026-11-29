# SPF examples

## Gain and FIR

- [`sine_gain.cpp`](sine_gain.cpp) runs `SinGenerator → Gain → VectorSink`. It scales 2,051 samples of a 4 kHz tone by `-0.5` and prints the number of captured samples.
- [`filter_sin.cpp`](filter_sin.cpp) adds 10, 25, and 40 kHz tones at 96 kS/s and passes them through a Hann-window FIR with a 20 kHz passband edge and a 30 kHz stopband edge.

Run these commands from the repository root. The FIR target uses `pkg-config` to find Eigen.

```sh
make -C examples                 # Build the command-line examples
make -C examples filter_sin      # Build just filter_sin
make -C examples run_sine_gain   # Build and run sine_gain
make -C examples run_filter_sin  # Build and run filter_sin
make -C examples clean           # Remove example binaries and dependency files
```

The run targets use `build/examples/` as their working directory. `filter_sin` writes `filter_sin.bin` there as raw `float32` samples. With NumPy and SciPy installed, compare the capture against a Python reference from the repository root.

```sh
python3 python/dsp_tests/filter_sin_dsp_test.py
python3 python/dsp_tests/filter_sin_dsp_test.py --plot  # Also requires Matplotlib
```

## Time-domain viewer

Each branch runs `SinGenerator → Throttle → TimePlot`. The top panel shows a 1 Hz tone, and the bottom shows a 2 Hz tone. Playback runs at 1 kS/s, and each panel shows the latest second of samples on a fixed sample axis from 0 to 999. Closing the window stops the sources and lets the graph drain. [Example source](plot_sine.cpp)

The GUI redraws independently of the graph. The throttle delivers 16 samples per batch, so at 1 kS/s each trace gets fresh data about every 16 ms. Smaller batches update the trace more often at the same sample rate.

Build and run from the repository root. The plot targets use CMake to fetch GLFW, Dear ImGui, and ImPlot on the first configure.

```sh
make -C examples plot_sine      # Build the viewer
make -C examples run_plot_sine  # Build and open the viewer
```

## Decimation spectrum

The example mixes a 3 kHz tone with zero-mean Gaussian noise. A `Tee` sends the noisy signal to the top frequency plot and to a `DownsamplingFir` with a factor of 3. The bottom plot shows the decimated stream. Both spectra peak at ±3 kHz, with a noise floor that changes as new samples arrive. The Nyquist range goes from ±24 kHz at 48 kS/s to ±8 kHz at 16 kS/s. [Example source](plot_decimation.cpp)

```sh
make -C examples run_plot_decimation
```
