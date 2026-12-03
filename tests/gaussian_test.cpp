
/**
 * @file    gaussian_test.cpp
 * @date    Nov 2026
 * @brief   Gaussian primitive unit tests
 */

#include <cmath>
#include <complex>
#include <cstddef>
#include <iostream>
#include <limits>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>
#include "spf/primitives/gaussian.hpp"

namespace {

    using Complex = std::complex<double>;

    constexpr std::size_t NSAMP = 1000000;
    constexpr unsigned int SEED = 42;
    constexpr double TOL = 0.01;

    void require(bool condition, const std::string& msg) {
        if (!condition)
            throw std::runtime_error(msg);
    }

    template <typename T>
    void require_close(T actual, T expected, double tol) {
        require(std::abs(actual - expected) <= tol,
                "Value outside tolerance");
    }

    template <typename T>
    void require_vector(const std::vector<T>& actual,
                        const std::vector<T>& expected) {
        require(actual.size() == expected.size(),
                "Vector size mismatch");

        for (std::size_t i = 0; i < actual.size(); i++)
            require(actual[i] == expected[i],
                    "Sample mismatch at index " + std::to_string(i));
    }

    template <typename T>
    T calculate_mean(std::span<const T> x) {
        T mean{};

        for (std::size_t i = 0; i < x.size(); i++)
            mean += x[i];

        return mean / static_cast<double>(x.size());
    }

    template <typename T>
    double calculate_variance(std::span<const T> x) {
        T mean = calculate_mean<T>(x);
        double variance = 0.0;

        for (std::size_t i = 0; i < x.size(); i++) {
            double error = std::abs(x[i] - mean);
            variance += error * error;
        }

        return variance / static_cast<double>(x.size());
    }

    void test_real_mean() {
        spf::primitives::Gaussian<double> noise(2.0, 1.0, SEED);

        std::vector<double> x = noise.get_samples(NSAMP);

        double mean = calculate_mean<double>(x);

        require_close(mean, 2.0, TOL);
    }

    void test_real_variance() {
        spf::primitives::Gaussian<double> noise(0.0, 2.0, SEED);

        std::vector<double> x = noise.get_samples(NSAMP);

        double variance = calculate_variance<double>(x);

        require_close(variance, 2.0, 2.0 * TOL);
    }

    void test_complex_mean() {
        Complex mu{1.0, -2.0};

        spf::primitives::Gaussian<Complex> noise(mu, 1.0, SEED);

        std::vector<Complex> x = noise.get_samples(NSAMP);

        Complex mean = calculate_mean<Complex>(x);

        require_close(mean, mu, TOL);
    }

    void test_complex_variance() {
        spf::primitives::Gaussian<Complex> noise(Complex{}, 2.0, SEED);

        std::vector<Complex> x = noise.get_samples(NSAMP);

        double variance = calculate_variance<Complex>(x);

        require_close(variance, 2.0, 2.0 * TOL);

        std::vector<double> real(NSAMP);
        std::vector<double> imag(NSAMP);

        for (std::size_t i = 0; i < x.size(); i++) {
            real[i] = x[i].real();
            imag[i] = x[i].imag();
        }

        double real_var = calculate_variance<double>(real);
        double imag_var = calculate_variance<double>(imag);

        require_close(real_var, 1.0, TOL);
        require_close(imag_var, 1.0, TOL);
    }

    void test_complex_independence() {
        spf::primitives::Gaussian<Complex> noise(Complex{}, 2.0, SEED);

        std::vector<Complex> x = noise.get_samples(NSAMP);

        Complex mean = calculate_mean<Complex>(x);
        double covariance = 0.0;

        for (std::size_t i = 0; i < x.size(); i++) {
            Complex error = x[i] - mean;
            covariance += error.real() * error.imag();
        }

        covariance /= static_cast<double>(x.size());

        require_close(covariance, 0.0, TOL);
    }

    void test_seed_reproducibility() {
        spf::primitives::Gaussian<double> noise1(0.0, 1.0, SEED);
        spf::primitives::Gaussian<double> noise2(0.0, 1.0, SEED);

        require_vector(noise1.get_samples(1024),
                       noise2.get_samples(1024));
    }

    void test_different_seeds() {
        spf::primitives::Gaussian<double> noise1(0.0, 1.0, SEED);
        spf::primitives::Gaussian<double> noise2(0.0, 1.0, SEED + 1);

        std::vector<double> x1 = noise1.get_samples(1024);
        std::vector<double> x2 = noise2.get_samples(1024);

        require(x1 != x2, "Different seeds produced identical sequences");
    }

    void test_reseed() {
        spf::primitives::Gaussian<double> noise(0.0, 1.0, SEED);

        std::vector<double> x1 = noise.get_samples(1023);

        noise.set_seed(SEED);

        std::vector<double> x2 = noise.get_samples(1023);

        require_vector(x1, x2);

        noise.set_seed(SEED + 1);

        spf::primitives::Gaussian<double> reference(0.0, 1.0, SEED + 1);

        require_vector(noise.get_samples(1023),
                       reference.get_samples(1023));
    }

    void test_reset() {
        spf::primitives::Gaussian<double> noise(0.0, 1.0, SEED);

        std::vector<double> x1 = noise.get_samples(1023);

        noise.reset();

        std::vector<double> x2 = noise.get_samples(1023);

        require_vector(x1, x2);

        noise.set_seed(SEED + 1);

        std::vector<double> x3 = noise.get_samples(1023);

        noise.reset();

        require_vector(x3, noise.get_samples(1023));
    }

    void test_set_params() {
        spf::primitives::Gaussian<double> noise(0.0, 1.0, SEED);

        noise.get_samples(1023);
        noise.set_params(3.0, 4.0);

        std::vector<double> x = noise.get_samples(NSAMP);

        double mean = calculate_mean<double>(x);
        double variance = calculate_variance<double>(x);

        require_close(mean, 3.0, 2.0 * TOL);
        require_close(variance, 4.0, 4.0 * TOL);
    }

    void test_complex_set_params() {
        spf::primitives::Gaussian<Complex> noise(Complex{}, 1.0, SEED);

        noise.get_samples(1024);

        Complex mu{2.0, -3.0};

        noise.set_params(mu, 4.0);

        std::vector<Complex> x = noise.get_samples(NSAMP);

        Complex mean = calculate_mean<Complex>(x);
        double variance = calculate_variance<Complex>(x);

        require_close(mean, mu, 2.0 * TOL);
        require_close(variance, 4.0, 4.0 * TOL);
    }

    void test_batch_continuity() {
        spf::primitives::Gaussian<double> noise1(0.0, 1.0, SEED);
        spf::primitives::Gaussian<double> noise2(0.0, 1.0, SEED);

        std::vector<double> expected = noise1.get_samples(1024);

        std::vector<double> x1 = noise2.get_samples(301);
        std::vector<double> x2 = noise2.get_samples(723);

        x1.insert(x1.end(), x2.begin(), x2.end());

        require_vector(x1, expected);

        noise2.reset();

        std::vector<double> x3(1024);

        for (std::size_t i = 0; i < x3.size(); i++)
            x3[i] = noise2.get_next();

        require_vector(x3, expected);
    }

    void test_span_output() {
        spf::primitives::Gaussian<double> noise1(0.0, 1.0, SEED);
        spf::primitives::Gaussian<double> noise2(0.0, 1.0, SEED);

        std::vector<double> expected = noise1.get_samples(1024);
        std::vector<double> x(1024);

        noise2.get_samples(std::span<double>(x));

        require_vector(x, expected);
    }

    void test_empty_batch() {
        spf::primitives::Gaussian<double> noise1(0.0, 1.0, SEED);
        spf::primitives::Gaussian<double> noise2(0.0, 1.0, SEED);

        require(noise1.get_samples(0).empty(),
                "Empty batch produced samples");

        noise1.get_samples(std::span<double>{});

        require_vector(noise1.get_samples(1024),
                       noise2.get_samples(1024));
    }

    void test_invalid_variance() {
        std::vector<double> invalid{
            0.0,
            -1.0,
            std::numeric_limits<double>::infinity(),
            -std::numeric_limits<double>::infinity(),
            std::numeric_limits<double>::quiet_NaN()
        };

        for (double var : invalid) {
            bool threw = false;

            try {
                spf::primitives::Gaussian<double> noise(0.0, var, SEED);
            }
            catch (const std::invalid_argument&) {
                threw = true;
            }

            require(threw, "Invalid constructor variance accepted");

            spf::primitives::Gaussian<double> noise(0.0, 1.0, SEED);
            spf::primitives::Gaussian<double> reference(0.0, 1.0, SEED);

            threw = false;

            try {
                noise.set_params(0.0, var);
            }
            catch (const std::invalid_argument&) {
                threw = true;
            }

            require(threw, "Invalid replacement variance accepted");

            require_vector(noise.get_samples(1024),
                           reference.get_samples(1024));
        }
    }

    void test_invalid_mean() {
        std::vector<double> invalid{
            std::numeric_limits<double>::infinity(),
            -std::numeric_limits<double>::infinity(),
            std::numeric_limits<double>::quiet_NaN()
        };

        for (double mu : invalid) {
            bool threw = false;

            try {
                spf::primitives::Gaussian<double> noise(mu, 1.0, SEED);
            }
            catch (const std::invalid_argument&) {
                threw = true;
            }

            require(threw, "Invalid real mean accepted");

            threw = false;

            try {
                spf::primitives::Gaussian<Complex> noise({0.0, mu}, 1.0, SEED);
            }
            catch (const std::invalid_argument&) {
                threw = true;
            }

            require(threw, "Invalid complex mean accepted");

            spf::primitives::Gaussian<double> noise(0.0, 1.0, SEED);
            spf::primitives::Gaussian<double> reference(0.0, 1.0, SEED);

            threw = false;

            try {
                noise.set_params(mu, 1.0);
            }
            catch (const std::invalid_argument&) {
                threw = true;
            }

            require(threw, "Invalid replacement mean accepted");

            require_vector(noise.get_samples(1024),
                           reference.get_samples(1024));
        }
    }

    void test_gaussian_distribution() {
        spf::primitives::Gaussian<double> noise(0.0, 1.0, SEED);

        std::vector<double> x = noise.get_samples(NSAMP);

        std::size_t within_one = 0;
        std::size_t within_two = 0;
        std::size_t within_three = 0;

        for (std::size_t i = 0; i < x.size(); i++) {
            double magnitude = std::abs(x[i]);

            if (magnitude <= 1.0)
                within_one++;

            if (magnitude <= 2.0)
                within_two++;

            if (magnitude <= 3.0)
                within_three++;
        }

        double p1 = static_cast<double>(within_one) / NSAMP;
        double p2 = static_cast<double>(within_two) / NSAMP;
        double p3 = static_cast<double>(within_three) / NSAMP;

        require_close(p1, 0.682689, 0.005);
        require_close(p2, 0.954500, 0.003);
        require_close(p3, 0.997300, 0.001);
    }
}

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "Expected test case name\n";
        return 1;
    }

    const std::string test = argv[1];

    try {
        if (test == "real_mean")
            test_real_mean();
        else if (test == "real_variance")
            test_real_variance();
        else if (test == "complex_mean")
            test_complex_mean();
        else if (test == "complex_variance")
            test_complex_variance();
        else if (test == "complex_independence")
            test_complex_independence();
        else if (test == "seed_reproducibility")
            test_seed_reproducibility();
        else if (test == "different_seeds")
            test_different_seeds();
        else if (test == "reseed")
            test_reseed();
        else if (test == "reset")
            test_reset();
        else if (test == "set_params")
            test_set_params();
        else if (test == "complex_set_params")
            test_complex_set_params();
        else if (test == "batch_continuity")
            test_batch_continuity();
        else if (test == "span_output")
            test_span_output();
        else if (test == "empty_batch")
            test_empty_batch();
        else if (test == "invalid_variance")
            test_invalid_variance();
        else if (test == "invalid_mean")
            test_invalid_mean();
        else if (test == "gaussian_distribution")
            test_gaussian_distribution();
        else
            throw std::runtime_error("Unknown test: " + test);
    }
    catch (const std::exception& e) {
        std::cerr << test << ": " << e.what() << '\n';
        return 1;
    }

    return 0;
}
