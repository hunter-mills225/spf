#include "spf/primitives/fft.hpp"

#include <unsupported/Eigen/FFT>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstddef>
#include <iomanip>
#include <iostream>
#include <limits>
#include <random>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace {

    using Clock = std::chrono::steady_clock;

    template <typename Complex>
    void check_results(const std::vector<Complex>& spf_output,
                       const std::vector<Complex>& eigen_output) {
        using Scalar = typename Complex::value_type;
        double absolute_tolerance = 1e-10;
        double relative_tolerance = 1e-10;
        if constexpr (std::is_same_v<Scalar, float>) {
            // Near-zero bins can still carry roundoff from larger bins.
            double peak = 0.0;
            for (const Complex& value : eigen_output)
                peak = std::max(peak, static_cast<double>(std::abs(value)));
            relative_tolerance = 16.0 * std::numeric_limits<Scalar>::epsilon();
            absolute_tolerance = relative_tolerance * peak;
        }
        for (std::size_t i = 0; i < spf_output.size(); ++i) {
            const double tolerance = std::max(absolute_tolerance,
                relative_tolerance * std::abs(eigen_output[i]));
            if (!(std::abs(spf_output[i] - eigen_output[i]) <= tolerance))
                throw std::runtime_error("SPF and Eigen results differ at index " + std::to_string(i));
        }
    }

    template <typename Transform, typename Complex>
    double time_transforms(Transform transform, const std::vector<Complex>& output,
                           std::size_t iterations) {
        const std::size_t index_mask = output.size() - 1;
        double checksum = 0.0;
        const Clock::time_point start = Clock::now();
        for (std::size_t i = 0; i < iterations; ++i) {
            transform();
            // Consume a varying output bin from each transform.
            checksum += output[i & index_mask].real();
        }
        const Clock::duration elapsed = Clock::now() - start;
        if (!std::isfinite(checksum))
            throw std::runtime_error("FFT checksum is not finite");
        return std::chrono::duration<double, std::nano>(elapsed).count() / iterations;
    }

    template <typename Complex, typename SpfTransform, typename EigenTransform>
    void compare(std::string_view direction, const std::vector<Complex>& spf_output,
                 const std::vector<Complex>& eigen_output, std::size_t iterations,
                 SpfTransform spf_transform, EigenTransform eigen_transform) {
        // Warm both transforms before timing, including Eigen's lazy plan setup.
        spf_transform();
        eigen_transform();
        check_results(spf_output, eigen_output);

        std::array<double, 5> spf_times{};
        std::array<double, 5> eigen_times{};
        for (std::size_t i = 0; i < spf_times.size(); ++i) {
            if (i % 2 == 0) {
                spf_times[i] = time_transforms(spf_transform, spf_output, iterations);
                eigen_times[i] = time_transforms(eigen_transform, eigen_output, iterations);
            } else {
                eigen_times[i] = time_transforms(eigen_transform, eigen_output, iterations);
                spf_times[i] = time_transforms(spf_transform, spf_output, iterations);
            }
        }
        std::sort(spf_times.begin(), spf_times.end());
        std::sort(eigen_times.begin(), eigen_times.end());
        const double spf_ns = spf_times[spf_times.size() / 2];
        const double eigen_ns = eigen_times[eigen_times.size() / 2];

        std::cout << std::setw(8) << spf_output.size() << std::setw(10) << direction
                  << std::setw(12) << iterations << std::setw(14) << spf_ns
                  << std::setw(14) << eigen_ns << std::setw(12) << spf_ns / eigen_ns << '\n';
    }

    template <typename Complex>
    void benchmark_size(std::size_t size, std::mt19937& random) {
        using Scalar = typename Complex::value_type;
        const std::size_t iterations = std::max<std::size_t>(32, 262144 / size);
        const Eigen::Index eigen_size = static_cast<Eigen::Index>(size);
        std::uniform_real_distribution<double> sample(-1.0, 1.0);
        std::vector<Complex> input(size);
        for (Complex& value : input)
            value = {static_cast<Scalar>(sample(random)), static_cast<Scalar>(sample(random))};

        spf::primitives::Fft<Complex> spf_fft(size);
        Eigen::FFT<Scalar> eigen_fft;
        std::vector<Complex> spf_output(size);
        std::vector<Complex> eigen_output(size);

        compare("forward", spf_output, eigen_output, iterations,
                [&] { spf_fft.forward(input, spf_output); },
                [&] { eigen_fft.fwd(eigen_output.data(), input.data(), eigen_size); });
        compare("inverse", spf_output, eigen_output, iterations,
                [&] { spf_fft.reverse(input, spf_output); },
                [&] { eigen_fft.inv(eigen_output.data(), input.data(), eigen_size); });
    }

    template <typename Complex>
    int benchmark_precision(std::string_view precision) {
        std::cout << precision << " FFT, median of five batches (ns per transform)\n"
                  << std::setw(8) << "Size" << std::setw(10) << "Direction"
                  << std::setw(12) << "Batch size" << std::setw(14) << "SPF ns"
                  << std::setw(14) << "Eigen ns" << std::setw(12) << "SPF/Eigen" << '\n'
                  << std::fixed << std::setprecision(2);

        std::mt19937 random(42);
        for (std::size_t size : {64, 256, 1024, 4096, 16384, 65536}) {
            try {
                benchmark_size<Complex>(size, random);
            }
            catch (const std::exception& e) {
                std::cerr << precision << " FFT benchmark failed at size " << size << ": " << e.what() << '\n';
                return 1;
            }
        }
        return 0;
    }

} // namespace

int main() {
    if (benchmark_precision<spf::complex64>("Complex single") != 0)
        return 1;
    std::cout << '\n';
    return benchmark_precision<spf::complex128>("Complex double");
}
