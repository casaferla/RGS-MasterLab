#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace rgsml::app::internal {
// Exploratory observation only: the first contiguous PREPARED window,
// not a full-track hum detector or a decision/repair threshold.
// Minimum genuine support is 200 ms; zero padding is not extra evidence.
struct RpOfflineScanH1Policy final {
    static constexpr std::size_t fft_size=65536U;
    static constexpr std::array<double,2> frequencies{50.0,60.0};
    std::size_t support;
    [[nodiscard]] static std::optional<RpOfflineScanH1Policy> make(
        std::int64_t rate,std::int64_t frames) noexcept {
        if(rate<1000||rate>192000||frames<3)return {};
        const auto length=std::min<std::int64_t>(frames,static_cast<std::int64_t>(fft_size));
        if(length<(rate+4)/5)return {};
        return RpOfflineScanH1Policy{static_cast<std::size_t>(length)};
    }
};
}
