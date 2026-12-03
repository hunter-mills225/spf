#include "spf/primitives/fft.hpp"

#include <cmath>
#include <complex>
#include <cstddef>
#include <iostream>
#include <numbers>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {

    using Complex = spf::complex128;

    template <typename T>
    concept HasPrimitiveFft = requires { typename spf::primitives::Fft<T>; };

    static_assert(HasPrimitiveFft<spf::complex64>);
    static_assert(HasPrimitiveFft<spf::complex128>);
    static_assert(!HasPrimitiveFft<spf::float32>);
    static_assert(!HasPrimitiveFft<std::complex<long double>>);

    template <typename T>
    void require_close(const std::vector<T>& actual,
                       const std::vector<Complex>& expected,
                       std::string_view label, double tolerance = 1e-10) {
        if (actual.size() != expected.size())
            throw std::runtime_error(std::string(label) + ": size mismatch");

        for (std::size_t i = 0; i < actual.size(); ++i) {
            if (!(std::abs(static_cast<Complex>(actual[i]) - expected[i]) <= tolerance)) {
                std::cerr << label << " (N=" << actual.size() << ") at index " << i
                          << ": expected " << expected[i] << ", got " << actual[i] << '\n';
                throw std::runtime_error("FFT result mismatch");
            }
        }
    }

    template <typename Exception, typename Operation>
    void require_throws(Operation operation, const char* message) {
        try {
            operation();
        }
        catch (const Exception&) {
            return;
        }
        throw std::runtime_error(message);
    }

    std::vector<Complex> direct_dft(std::span<const Complex> input, bool inverse) {
        const double size = static_cast<double>(input.size());
        const double angle = (inverse ? 2.0 : -2.0) * std::numbers::pi / size;
        std::vector<Complex> output(input.size());

        for (std::size_t k = 0; k < input.size(); ++k) {
            for (std::size_t n = 0; n < input.size(); ++n)
                output[k] += input[n] * std::polar(1.0, angle * k * n);
            if (inverse)
                output[k] /= size;
        }
        return output;
    }

    template <typename T>
    void test_transforms(double tolerance) {
        using Scalar = typename T::value_type;
        spf::primitives::Fft<T> fft(8);

        for (std::size_t size : {8, 1, 2, 128, 32}) {
            fft.set_size(size);
            if (fft.get_size() != size)
                throw std::runtime_error("FFT size did not update");

            std::vector<T> input(size);
            for (std::size_t i = 0; i < size; ++i)
                input[i] = {static_cast<Scalar>(std::cos(0.37 * i)),
                            static_cast<Scalar>(std::sin(0.71 * i) - 0.5)};

            const std::vector<Complex> reference(input.begin(), input.end());
            const std::vector<Complex> expected_forward = direct_dft(reference, false);
            const std::vector<Complex> expected_inverse = direct_dft(reference, true);
            const std::vector<T> spectrum = fft.forward(input);
            require_close(spectrum, expected_forward, "Forward FFT", tolerance);
            require_close(fft.reverse(input), expected_inverse, "Inverse FFT", tolerance);
            require_close(fft.reverse(spectrum), reference, "Round trip", tolerance);

            std::vector<T> output(size);
            fft.forward(input, output);
            require_close(output, expected_forward, "Forward FFT into a buffer", tolerance);
            fft.reverse(input, output);
            require_close(output, expected_inverse, "Inverse FFT into a buffer", tolerance);
        }
    }

    void test_shift() {
        const std::vector<Complex> input{0, 1, 2, 3, 4, 5, 6, 7};
        const std::vector<Complex> expected{4, 5, 6, 7, 0, 1, 2, 3};
        spf::primitives::Fft<Complex> fft(input.size());

        std::vector<Complex> in_place = input;
        fft.shift(in_place);
        require_close(in_place, expected, "In-place shift");

        std::vector<Complex> output(input.size());
        fft.shift(input, output);
        require_close(output, expected, "Out-of-place shift");
    }

    void test_invalid_sizes() {
        spf::primitives::Fft<Complex> fft(8);
        for (std::size_t size : {0, 3}) {
            require_throws<std::invalid_argument>([&] { spf::primitives::Fft<Complex> invalid(size); },
                                                  "Constructor accepted an invalid size");
            require_throws<std::invalid_argument>([&] { fft.set_size(size); },
                                                  "set_size accepted an invalid size");
        }
        if (fft.get_size() != 8)
            throw std::runtime_error("Invalid resize changed the FFT size");

        const std::vector<Complex> input(8);
        std::vector<Complex> output(8);
        const std::span<const Complex> short_input = std::span(input).first(7);
        const std::span<Complex> short_output = std::span(output).first(7);
        require_throws<std::logic_error>([&] { fft.forward(short_input, output); },
                                         "Forward FFT accepted a short input");
        require_throws<std::logic_error>([&] { fft.reverse(input, short_output); },
                                         "Inverse FFT accepted a short output");
    }

} // namespace

int main() {
    try {
        test_transforms<spf::complex64>(2e-5);
        test_transforms<spf::complex128>(1e-10);
        test_shift();
        test_invalid_sizes();
    }
    catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
