#include "spf/core/types/type_traits.hpp"

namespace {

template <typename T>
constexpr bool maps_to(spf::SampleFormat format) {
    return spf::is_supported_sample_v<T> && spf::is_supported_sample_v<const T> &&
           spf::sample_format_v<T> == format && spf::sample_format_v<const T> == format;
}

using spf::SampleFormat;
static_assert(maps_to<spf::float32>(SampleFormat::float32));
static_assert(maps_to<spf::float64>(SampleFormat::float64));
static_assert(maps_to<spf::complex64>(SampleFormat::complex64));
static_assert(maps_to<spf::complex128>(SampleFormat::complex128));
static_assert(maps_to<spf::int8>(SampleFormat::int8));
static_assert(maps_to<spf::int16>(SampleFormat::int16));
static_assert(maps_to<spf::int32>(SampleFormat::int32));
static_assert(maps_to<spf::int64>(SampleFormat::int64));
static_assert(maps_to<spf::uint8>(SampleFormat::uint8));
static_assert(maps_to<spf::uint16>(SampleFormat::uint16));
static_assert(maps_to<spf::uint32>(SampleFormat::uint32));
static_assert(maps_to<spf::uint64>(SampleFormat::uint64));

struct UnsupportedSample {};
static_assert(!spf::is_supported_sample_v<UnsupportedSample>);
static_assert(spf::sample_format_v<UnsupportedSample> == SampleFormat::unknown);

} // namespace

int main() {}
