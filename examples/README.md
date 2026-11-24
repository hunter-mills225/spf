# SPF examples

- [`sine_gain.cpp`](sine_gain.cpp) runs `SinGenerator → Gain → VectorSink`. It scales 2,051 samples of a 4 kHz tone by `-0.5` and prints the number of captured samples.
- [`filter_sin.cpp`](filter_sin.cpp) adds 10, 25, and 40 kHz tones at 96 kS/s and passes them through a Hann-window FIR with a 20 kHz passband edge and a 30 kHz stopband edge.

Run these commands from the repository root. The FIR target uses `pkg-config` to find Eigen.

```sh
make -C examples                 # Build both examples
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
