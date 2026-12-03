
/**
 * @file    fir_primitive_test.cpp
 * @date    Nov 2026
 * @brief   FIR primitive unit tests
 */

#include <cmath>
#include <complex>
#include <cstddef>
#include <iostream>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>
#include "spf/primitives/fir.hpp"

namespace {

    constexpr double TOL = 1e-10;

    using Complex = std::complex<double>;

    void require(bool condition, const std::string& msg) {
        if (!condition)
            throw std::runtime_error(msg);
    }

    template <typename T>
    void require_close(T actual, T expected) {
        require(std::abs(actual - expected) <= TOL,
                "Sample mismatch");
    }

    template <typename T>
    void require_vector(const std::vector<T>& actual,
                        const std::vector<T>& expected) {
        require(actual.size() == expected.size(),
                "Vector size mismatch");

        for (std::size_t i = 0; i < actual.size(); i++)
            require(std::abs(actual[i] - expected[i]) <= TOL,
                    "Sample mismatch at index " + std::to_string(i));
    }

    void test_impulse() {
        std::vector<double> taps{0.1, 0.2, 0.3, 0.4};
        spf::primitives::Fir<double> fir(taps);

        std::vector<double> x{1.0, 0.0, 0.0, 0.0};
        std::vector<double> y = fir.filter(x);

        require_vector(y, taps);
    }

    void test_step() {
        spf::primitives::Fir<double> fir({0.25, 0.25, 0.25, 0.25});

        std::vector<double> x(8, 1.0);
        std::vector<double> expected{
            0.25, 0.5, 0.75, 1.0,
            1.0, 1.0, 1.0, 1.0
        };

        require_vector(fir.filter(x), expected);
    }

    void test_convolution() {
        spf::primitives::Fir<double> fir({1.0, 2.0, 3.0});

        std::vector<double> x{1.0, 2.0, 3.0, 4.0};
        std::vector<double> expected{
            1.0, 4.0, 10.0, 16.0, 17.0, 12.0
        };

        std::vector<double> y = fir.filter(x);
        std::vector<double> tail = fir.drain();

        y.insert(y.end(), tail.begin(), tail.end());

        require_vector(y, expected);
    }

    void test_single_tap() {
        spf::primitives::Fir<double> fir({2.0});

        std::vector<double> x{1.0, 2.0, 3.0};
        std::vector<double> expected{2.0, 4.0, 6.0};

        require_vector(fir.filter(x), expected);
        require(fir.drain().empty(), "Single-tap FIR has a tail");
    }

    void test_batch_continuity() {
        std::vector<double> taps{0.1, 0.2, 0.3, 0.4};

        spf::primitives::Fir<double> fir1(taps);
        spf::primitives::Fir<double> fir2(taps);

        std::vector<double> x(1024);

        for (std::size_t i = 0; i < x.size(); i++)
            x[i] = std::sin(0.1 * static_cast<double>(i));

        std::vector<double> expected = fir1.filter(x);

        std::span<const double> input(x);

        std::vector<double> y1 = fir2.filter(input.first(300));
        std::vector<double> y2 = fir2.filter(input.subspan(300));

        y1.insert(y1.end(), y2.begin(), y2.end());

        require_vector(y1, expected);
        require_vector(fir1.drain(), fir2.drain());
    }

    void test_circular_wrap() {
        std::vector<double> taps{0.1, -0.2, 0.3, 0.4, -0.5};
        spf::primitives::Fir<double> fir(taps);

        std::vector<double> x(1024);
        std::vector<double> expected(x.size(), 0.0);

        for (std::size_t i = 0; i < x.size(); i++)
            x[i] = std::sin(0.1 * static_cast<double>(i));

        /* Direct convolution golden model */
        for (std::size_t i = 0; i < x.size(); i++) {
            for (std::size_t j = 0; j < taps.size(); j++) {
                if (i >= j)
                    expected[i] += taps[j] * x[i - j];
            }
        }

        require_vector(fir.filter(x), expected);
    }

    void test_complex() {
        spf::primitives::Fir<Complex, double> fir({0.5, 0.5});

        std::vector<Complex> x{
            {1.0, 2.0},
            {3.0, 4.0},
            {5.0, 6.0}
        };

        std::vector<Complex> expected{
            {0.5, 1.0},
            {2.0, 3.0},
            {4.0, 5.0}
        };

        require_vector(fir.filter(x), expected);

        std::vector<Complex> expected_tail{{2.5, 3.0}};

        require_vector(fir.drain(), expected_tail);
    }

    void test_drain() {
        spf::primitives::Fir<double> fir({1.0, 2.0, 3.0, 4.0});

        require_close(fir.get_next(1.0), 1.0);
        require(fir.tail_remaining() == 3,
                "Incorrect tail size");

        std::vector<double> expected{2.0, 3.0, 4.0};

        require_vector(fir.drain(), expected);
        require(fir.tail_remaining() == 0,
                "Tail not fully drained");
    }

    void test_partial_drain() {
        spf::primitives::Fir<double> fir({1.0, 2.0, 3.0, 4.0, 5.0});

        fir.get_next(1.0);

        std::vector<double> y1(2);
        std::vector<double> y2(4);

        require(fir.drain(y1) == 2,
                "Incorrect first drain count");

        require(fir.tail_remaining() == 2,
                "Incorrect remaining tail");

        require(fir.drain(y2) == 2,
                "Incorrect second drain count");

        y2.resize(2);

        require_vector(y1, std::vector<double>{2.0, 3.0});
        require_vector(y2, std::vector<double>{4.0, 5.0});

        require(fir.tail_remaining() == 0,
                "Tail not fully drained");
    }

    void test_empty_drain() {
        spf::primitives::Fir<double> fir({1.0, 2.0, 3.0});

        require(fir.drain().empty(),
                "Unused filter produced a tail");

        fir.get_next(1.0);
        fir.drain();

        require(fir.drain().empty(),
                "Repeated drain produced samples");
    }

    void test_reset() {
        spf::primitives::Fir<double> fir({0.1, 0.2, 0.3});

        std::vector<double> x(128, 1.0);

        std::vector<double> y1 = fir.filter(x);

        fir.reset();

        require(fir.tail_remaining() == 0,
                "Reset did not clear tail");

        std::vector<double> y2 = fir.filter(x);

        require_vector(y1, y2);
    }

    void test_set_taps() {
        spf::primitives::Fir<double> fir({1.0, 2.0});

        fir.get_next(10.0);
        fir.get_next(20.0);

        fir.set_taps({0.25, 0.25, 0.25, 0.25});

        require(fir.ntaps() == 4,
                "Incorrect tap count");

        require(fir.tail_remaining() == 0,
                "Reconfiguration did not clear tail");

        std::vector<double> x(4, 1.0);
        std::vector<double> expected{0.25, 0.5, 0.75, 1.0};

        require_vector(fir.filter(x), expected);
    }

    void test_empty_input() {
        spf::primitives::Fir<double> fir({1.0, 2.0, 3.0});

        std::vector<double> x;

        require(fir.filter(x).empty(),
                "Empty input produced output");

        require(fir.tail_remaining() == 0,
                "Empty input modified filter state");

        require_close(fir.get_next(1.0), 1.0);
    }

    void test_invalid_taps() {
        bool threw = false;

        try {
            spf::primitives::Fir<double> fir(std::vector<double>{});
        }
        catch (const std::invalid_argument&) {
            threw = true;
        }

        require(threw, "Empty taps were accepted");

        spf::primitives::Fir<double> fir({1.0, 2.0});

        threw = false;

        try {
            fir.set_taps({});
        }
        catch (const std::invalid_argument&) {
            threw = true;
        }

        require(threw, "Empty replacement taps were accepted");
        require(fir.ntaps() == 2, "Invalid taps modified filter");
    }

    void test_output_capacity() {
        spf::primitives::Fir<double> fir({1.0, 2.0, 3.0});

        std::vector<double> x(8, 1.0);
        std::vector<double> y(4);

        bool threw = false;

        try {
            fir.filter(x, y);
        }
        catch (const std::invalid_argument&) {
            threw = true;
        }

        require(threw, "Insufficient output space was accepted");
        require(fir.tail_remaining() == 0,
                "Failed operation modified filter state");
    }
}

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "Expected test case name\n";
        return 1;
    }

    const std::string test = argv[1];

    try {
        if (test == "impulse")
            test_impulse();
        else if (test == "step")
            test_step();
        else if (test == "convolution")
            test_convolution();
        else if (test == "single_tap")
            test_single_tap();
        else if (test == "batch_continuity")
            test_batch_continuity();
        else if (test == "circular_wrap")
            test_circular_wrap();
        else if (test == "complex")
            test_complex();
        else if (test == "drain")
            test_drain();
        else if (test == "partial_drain")
            test_partial_drain();
        else if (test == "empty_drain")
            test_empty_drain();
        else if (test == "reset")
            test_reset();
        else if (test == "set_taps")
            test_set_taps();
        else if (test == "empty_input")
            test_empty_input();
        else if (test == "invalid_taps")
            test_invalid_taps();
        else if (test == "output_capacity")
            test_output_capacity();
        else
            throw std::runtime_error("Unknown test: " + test);
    }
    catch (const std::exception& e) {
        std::cerr << test << ": " << e.what() << '\n';
        return 1;
    }

    return 0;
}
