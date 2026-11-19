#include "spf/core/types/data_types.hpp"

#include <iostream>
#include <string_view>

int main() {
    using spf::SampleFormat;
    struct FormatName {
        SampleFormat format;
        std::string_view name;
    };

    constexpr FormatName cases[] = {
        {SampleFormat::unknown, "unknown"},
        {SampleFormat::float32, "float32"},
        {SampleFormat::float64, "float64"},
        {SampleFormat::complex64, "complex64"},
        {SampleFormat::complex128, "complex128"},
        {SampleFormat::int8, "int8"},
        {SampleFormat::int16, "int16"},
        {SampleFormat::int32, "int32"},
        {SampleFormat::int64, "int64"},
        {SampleFormat::uint8, "uint8"},
        {SampleFormat::uint16, "uint16"},
        {SampleFormat::uint32, "uint32"},
        {SampleFormat::uint64, "uint64"},
    };

    bool passed = true;
    for (const auto& [format, expected] : cases) {
        const std::string_view actual = spf::to_string(format);
        if (actual != expected) {
            std::cerr << "Expected format name '" << expected << "', got '" << actual << "'\n";
            passed = false;
        }
    }
    return passed ? 0 : 1;
}
