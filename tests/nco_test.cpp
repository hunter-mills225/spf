#include <cmath>
#include <complex>
#include <cstddef>
#include <iostream>
#include <numbers>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "spf/primitives/nco.hpp"

namespace {

    using Complex = std::complex<double>;

    constexpr double PI = std::numbers::pi;
    constexpr double FS = 1e6;
    constexpr double TOL = 2e-3;
    constexpr std::size_t NSAMP = 4096;

    void require(bool condition, const std::string& message) {
        if (!condition)
            throw std::runtime_error(message);
    }

    void require_near(double actual, double expected, double tolerance, std::size_t index) {
        require(std::abs(actual - expected) <= tolerance,
            "Sample " + std::to_string(index) +
            ": expected " + std::to_string(expected) +
            ", received " + std::to_string(actual));
    }

    void require_near(Complex actual, Complex expected, double tolerance, std::size_t index) {
        require_near(actual.real(), expected.real(), tolerance, index);
        require_near(actual.imag(), expected.imag(), tolerance, index);
    }

    void test_real_tone() {
        constexpr double FREQ = 100e3;

        spf::primitives::Nco<double> nco({
            .fs = FS,
            .f = FREQ,
            .chirp_rate = 0.0
        });

        std::vector<double> samples = nco.get_samples(NSAMP);

        require(samples.size() == NSAMP, "Incorrect sample count");

        for (std::size_t i = 0; i < NSAMP; i++) {
            double phase = 2.0 * PI * FREQ * i / FS;
            double expected = std::cos(phase);

            require_near(samples[i], expected, TOL, i);
        }
    }

    void test_complex_tone() {
        constexpr double FREQ = 100e3;

        spf::primitives::Nco<Complex> nco({
            .fs = FS,
            .f = FREQ,
            .chirp_rate = 0.0
        });

        for (std::size_t i = 0; i < NSAMP; i++) {
            double phase = 2.0 * PI * FREQ * i / FS;
            Complex expected = std::polar(1.0, phase);

            require_near(nco.get_next(), expected, TOL, i);
        }
    }

    void test_negative_frequency() {
        constexpr double FREQ = -100e3;

        spf::primitives::Nco<Complex> nco({
            .fs = FS,
            .f = FREQ,
            .chirp_rate = 0.0
        });

        for (std::size_t i = 0; i < NSAMP; i++) {
            double phase = 2.0 * PI * FREQ * i / FS;
            Complex expected = std::polar(1.0, phase);

            require_near(nco.get_next(), expected, TOL, i);
        }
    }

    void test_zero_frequency() {
        spf::primitives::Nco<Complex> nco({
            .fs = FS,
            .f = 0.0,
            .chirp_rate = 0.0
        });

        for (std::size_t i = 0; i < NSAMP; i++)
            require_near(nco.get_next(), Complex{1.0, 0.0}, TOL, i);
    }

    void test_amplitude() {
        constexpr double AMP = 0.5;

        spf::primitives::Nco<Complex> nco({
            .fs = FS,
            .f = 100e3,
            .chirp_rate = 0.0,
            .amp = AMP
        });

        for (std::size_t i = 0; i < NSAMP; i++)
            require_near(std::abs(nco.get_next()), AMP, 1e-10, i);
    }

    void test_initial_phase() {
        spf::primitives::Nco<Complex> nco({
            .fs = FS,
            .f = 100e3,
            .chirp_rate = 0.0,
            .phi = PI / 2.0
        });

        require_near(nco.get_next(), Complex{0.0, 1.0}, TOL, 0);
    }

    void test_chirp(double chirp_rate) {
        constexpr double FREQ = 100e3;
        constexpr std::size_t COUNT = 512;

        spf::primitives::Nco<Complex> nco({
            .fs = FS,
            .f = FREQ,
            .chirp_rate = chirp_rate
        });

        for (std::size_t i = 0; i < COUNT; i++) {
            double n = static_cast<double>(i);
            double phase = 2.0 * PI * (FREQ * n / FS +
                chirp_rate * n * (n - 1.0) / (2.0 * FS * FS));

            Complex expected = std::polar(1.0, phase);

            require_near(nco.get_next(), expected, TOL, i);
        }
    }

    void test_clear() {
        spf::primitives::Nco<Complex> nco({
            .fs = FS,
            .f = 100e3,
            .chirp_rate = 1e8,
            .phi = PI / 4.0
        });

        std::vector<Complex> first = nco.get_samples(NSAMP);

        nco.clear();

        std::vector<Complex> second = nco.get_samples(NSAMP);

        require(first == second, "Clear did not restore initial state");
    }

    void test_reconfiguration() {
        spf::primitives::Nco<Complex> nco({
            .fs = FS,
            .f = 100e3,
            .chirp_rate = 1e8
        });

        nco.get_samples(NSAMP);

        nco.set_nco_config({
            .fs = FS,
            .f = 200e3,
            .chirp_rate = 0.0,
            .phi = PI / 2.0,
            .amp = 0.5
        });

        for (std::size_t i = 0; i < NSAMP; i++) {
            double phase = PI / 2.0 + 2.0 * PI * 200e3 * i / FS;
            Complex expected = std::polar(0.5, phase);

            require_near(nco.get_next(), expected, TOL, i);
        }
    }

    void test_batch_continuity() {
        spf::primitives::NCOConfig config{
            .fs = FS,
            .f = 100e3,
            .chirp_rate = 1e8
        };

        spf::primitives::Nco<Complex> nco1(config);
        spf::primitives::Nco<Complex> nco2(config);

        std::vector<Complex> full = nco1.get_samples(1024);
        std::vector<Complex> first = nco2.get_samples(300);
        std::vector<Complex> second = nco2.get_samples(724);

        first.insert(first.end(), second.begin(), second.end());

        require(full == first, "Oscillator state changed between batches");
    }

    void test_empty_batch() {
        spf::primitives::Nco<Complex> nco({
            .fs = FS,
            .f = 100e3,
            .chirp_rate = 0.0
        });

        require(nco.get_samples(0).empty(), "Expected an empty vector");
        require_near(nco.get_next(), Complex{1.0, 0.0}, TOL, 0);
    }

} // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "Usage: nco_test <test_case>\n";
        return 1;
    }

    const std::string_view test_case = argv[1];

    try {
        if (test_case == "real_tone")
            test_real_tone();
        else if (test_case == "complex_tone")
            test_complex_tone();
        else if (test_case == "negative_frequency")
            test_negative_frequency();
        else if (test_case == "zero_frequency")
            test_zero_frequency();
        else if (test_case == "amplitude")
            test_amplitude();
        else if (test_case == "initial_phase")
            test_initial_phase();
        else if (test_case == "linear_chirp")
            test_chirp(1e8);
        else if (test_case == "negative_chirp")
            test_chirp(-1e8);
        else if (test_case == "clear")
            test_clear();
        else if (test_case == "reconfiguration")
            test_reconfiguration();
        else if (test_case == "batch_continuity")
            test_batch_continuity();
        else if (test_case == "empty_batch")
            test_empty_batch();
        else
            throw std::runtime_error("Unknown test case");
    }
    catch (const std::exception& e) {
        std::cerr << test_case << " FAILED: " << e.what() << '\n';
        return 1;
    }

    std::cout << test_case << " PASSED\n";

    return 0;
}
