#include <array>
#include <cmath>
#include <cstddef>
#include <iostream>
#include <span>
#include <string_view>
#include <vector>
#include "spf/filter/filter_design.hpp"

namespace {

    using WindowGenerator = std::vector<double> (*)(std::size_t);

    bool check_samples(std::string_view name, const std::vector<double>& actual,
                       std::span<const double> expected) {
        constexpr double tolerance = 1e-12;
        if (actual.size() != expected.size()) {
            std::cerr << name << ": expected " << expected.size()
                      << " samples, got " << actual.size() << '\n';
            return false;
        }

        for (std::size_t i = 0; i < expected.size(); ++i) {
            if (!(std::abs(actual[i] - expected[i]) <= tolerance)) {
                std::cerr << name << " (length " << expected.size() << "), sample " << i
                          << ": expected " << expected[i] << ", got " << actual[i] << '\n';
                return false;
            }
        }
        return true;
    }

    bool check_window(std::string_view name, WindowGenerator generate,
                      std::array<double, 4> even, std::array<double, 5> odd) {
        constexpr std::array singleton{1.0};
        return check_samples(name, generate(0), {}) &&
               check_samples(name, generate(singleton.size()), singleton) &&
               check_samples(name, generate(even.size()), even) &&
               check_samples(name, generate(odd.size()), odd);
    }

    bool check_transition_k() {
        using spf::filter::WindowType;
        using spf::filter::window_transition_k;

        if (window_transition_k(WindowType::Bartlett) != 3.05 ||
            window_transition_k(WindowType::Blackman) != 5.5 ||
            window_transition_k(WindowType::Hamming) != 3.3 ||
            window_transition_k(WindowType::Hanning) != 3.1) {
            std::cerr << "Unexpected fixed-window transition constant\n";
            return false;
        }

        return true;
    }

} // namespace

int main() {
    using namespace spf::filter;

    const bool bartlett = check_window("Bartlett", calculate_bartlett<double>,
                                       {0, 2.0 / 3, 2.0 / 3, 0}, {0, 0.5, 1, 0.5, 0});
    const bool blackman = check_window("Blackman", calculate_blackman<double>,
                                       {0, 0.63, 0.63, 0}, {0, 0.34, 1, 0.34, 0});
    const bool hamming = check_window("Hamming", calculate_hamming<double>,
                                      {0.08, 0.77, 0.77, 0.08}, {0.08, 0.54, 1, 0.54, 0.08});
    const bool hanning = check_window("Hanning", calculate_hanning<double>,
                                      {0, 0.75, 0.75, 0}, {0, 0.5, 1, 0.5, 0});
    const bool transition = check_transition_k();
    return bartlett && blackman && hamming && hanning && transition ? 0 : 1;
}
