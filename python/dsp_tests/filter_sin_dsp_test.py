"""Check the filter_sin capture against SciPy and measure the three output tones."""

import argparse
from pathlib import Path

import numpy as np
from scipy.signal import firwin

# Match examples/filter_sin.cpp. The example generates one second of float32 samples.
SAMPLE_RATE = 96_000
INPUT_SAMPLES = SAMPLE_RATE
TONES_HZ = (10_000, 25_000, 40_000)
CUTOFF_HZ = 25_000  # Midpoint of the 20 kHz and 30 kHz band edges.
MAX_PASSBAND_DB = 2.0
MIN_STOPBAND_DB = 80.0
DEFAULT_CAPTURE = Path(__file__).resolve().parents[2] / "build/examples/filter_sin.bin"


def check_capture(path: Path, *, plot: bool = False) -> None:
    data = path.read_bytes()
    if len(data) % np.dtype(np.float32).itemsize:
        raise ValueError("Capture contains a partial float32 sample")
    actual = np.frombuffer(data, dtype=np.float32)

    # A full convolution includes the FIR tail of num_taps - 1 samples.
    num_taps = actual.size - INPUT_SAMPLES + 1
    if not 1 <= num_taps <= 1024:
        raise ValueError(f"Unexpected capture length of {actual.size} samples")
    if not np.isfinite(actual).all():
        raise ValueError("Capture contains nonfinite samples")

    t = np.arange(INPUT_SAMPLES) / SAMPLE_RATE
    mixed = np.zeros(INPUT_SAMPLES, dtype=np.float32)
    for frequency in TONES_HZ:
        mixed += np.cos(2 * np.pi * frequency * t).astype(np.float32)

    taps = firwin(num_taps, CUTOFF_HZ, fs=SAMPLE_RATE, window="hann").astype(np.float32)
    expected = np.convolve(mixed, taps, mode="full")
    try:
        check_samples(actual, expected, num_taps)
    finally:
        if plot:
            plot_comparison(actual, expected)


def check_samples(actual: np.ndarray, expected: np.ndarray, num_taps: int) -> None:
    np.testing.assert_allclose(actual, expected, rtol=0, atol=3e-6)

    # The middle half-second excludes both transients and has whole cycles of every tone.
    steady = actual[INPUT_SAMPLES // 4 : 3 * INPUT_SAMPLES // 4]
    spectrum = np.fft.rfft(steady)
    bins = np.array(TONES_HZ) * steady.size // SAMPLE_RATE
    amplitudes = 2 * np.abs(spectrum[bins]) / steady.size
    with np.errstate(divide="ignore"):
        gains_db = 20 * np.log10(amplitudes)

    if abs(gains_db[0]) > MAX_PASSBAND_DB:
        raise AssertionError(f"10 kHz passband gain is {gains_db[0]:.2f} dB")
    if gains_db[2] > -MIN_STOPBAND_DB:
        raise AssertionError(f"40 kHz stopband gain is {gains_db[2]:.2f} dB")

    max_error = np.max(np.abs(actual - expected))
    print(f"PASS: {actual.size} samples, {num_taps} taps, maximum error {max_error:.3g}")
    for frequency, gain in zip(TONES_HZ, gains_db):
        print(f"  {frequency / 1000:g} kHz: {gain:+.2f} dB")


def plot_comparison(actual: np.ndarray, expected: np.ndarray) -> None:
    import matplotlib.pyplot as plt

    time_ms = np.arange(actual.size) * (1000 / SAMPLE_RATE)
    figure, (waveform, error) = plt.subplots(2, 1, figsize=(10, 6), constrained_layout=True)
    figure.suptitle("filter_sin capture vs. SciPy reference")

    waveform.plot(time_ms, actual, label="SPF capture")
    waveform.plot(time_ms, expected, "--", label="SciPy reference")
    waveform.set(xlim=(0, 2), xlabel="Time (ms)", ylabel="Amplitude")
    waveform.legend()

    error.plot(time_ms, actual - expected, linewidth=0.7)
    error.set(xlabel="Time (ms)", ylabel="SPF − SciPy")

    plt.show()


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("capture", type=Path, nargs="?", default=DEFAULT_CAPTURE)
    parser.add_argument("--plot", action="store_true", help="show the waveform comparison and sample error")
    args = parser.parse_args()
    try:
        check_capture(args.capture, plot=args.plot)
    except FileNotFoundError:
        parser.exit(1, f"Capture not found at {args.capture}. Run make -C examples run_filter_sin first.\n")
    except (OSError, ValueError, AssertionError) as error:
        parser.exit(1, f"FAIL: {error}\n")


if __name__ == "__main__":
    main()
