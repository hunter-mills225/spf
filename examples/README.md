# SPF examples

[`sine_gain.cpp`](sine_gain.cpp) runs `SinGenerator → Gain → VectorSink`. It generates 2,051 samples of a 4 kHz tone at 32 kS/s, scales them by `-0.5`, and collects the result in a vector.

Build and run from the repository root with a C++20 compiler.

```sh
mkdir -p build
c++ -std=c++20 -I include examples/sine_gain.cpp -o build/sine_gain_example
./build/sine_gain_example
```

The example prints `Captured 2051 samples`.
