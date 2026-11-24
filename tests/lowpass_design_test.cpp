#include <cmath>
#include <cstddef>
#include <iostream>
#include <numeric>
#include <stdexcept>
#include "spf/filter/filter_design.hpp"

namespace {

    using spf::filter::design_lowpass;
    using spf::filter::FIRSpecs;
    using spf::filter::WindowType;

    bool check_design() {
        constexpr FIRSpecs specs{48000.0, 5000.0, 7000.0, 0.03, 54.0};
        const auto initial = design_lowpass(specs, WindowType::Hamming, 81);
        if (!(initial.measured_attenuation_db < specs.stopband_attenuation_db) ||
            !(initial.measured_ripple_db > specs.passband_ripple_db)) {
            std::cerr << "The fixed-length design should report that 81 taps miss the targets\n";
            return false;
        }

        const auto design = design_lowpass(specs, WindowType::Hamming);
        if (design.taps.size() != 82 ||
            !(design.measured_attenuation_db >= specs.stopband_attenuation_db) ||
            !(design.measured_ripple_db <= specs.passband_ripple_db)) {
            std::cerr << "Expected the search to find a design at 82 taps\n";
            return false;
        }

        constexpr double tolerance = 1e-12;
        for (std::size_t i = 0; i < design.taps.size(); ++i) {
            if (!std::isfinite(design.taps[i]) ||
                std::abs(design.taps[i] - design.taps[design.taps.size() - 1 - i]) > tolerance) {
                std::cerr << "Expected finite, symmetric taps\n";
                return false;
            }
        }
        const double dc_gain = std::accumulate(design.taps.begin(), design.taps.end(), 0.0);
        if (std::abs(dc_gain - 1.0) > tolerance) {
            std::cerr << "Expected unity DC gain\n";
            return false;
        }
        return true;
    }

    bool check_tap_limit() {
        constexpr FIRSpecs specs{48000.0, 5000.0, 5160.0, 0.5, 200.0};
        if (design_lowpass(specs, WindowType::Hamming, 1024).taps.size() != 1024) {
            std::cerr << "Expected the fixed-length design to allow exactly 1024 taps\n";
            return false;
        }

        try {
            design_lowpass(specs, WindowType::Hamming, 1025);
            std::cerr << "Expected the fixed-length design to reject 1025 taps\n";
            return false;
        } catch (const std::invalid_argument&) {
        }

        try {
            design_lowpass(specs, WindowType::Hamming);
            std::cerr << "Expected the search to fail at the tap cap for an unreachable target\n";
            return false;
        } catch (const std::runtime_error&) {
            return true;
        }
    }

    bool check_invalid_edges() {
        constexpr FIRSpecs specs{48000.0, 7000.0, 5000.0, 0.5, 45.0};
        try {
            design_lowpass(specs, WindowType::Hamming);
        } catch (const std::invalid_argument&) {
            return true;
        }
        std::cerr << "Expected the designer to reject reversed band edges\n";
        return false;
    }

} // namespace

int main() {
    const bool design = check_design();
    const bool tap_limit = check_tap_limit();
    const bool invalid_edges = check_invalid_edges();
    return design && tap_limit && invalid_edges ? 0 : 1;
}
