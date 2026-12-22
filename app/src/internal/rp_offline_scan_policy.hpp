#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <limits>

namespace rgsml::app::internal {
// Exploratory observations only: bounded, disjoint PREPARED windows.
// Not a full-track hum detector or a decision/repair threshold.
// Minimum genuine support is 200 ms; zero padding is not extra evidence.
struct RpOfflineScanH1Policy final {
    static constexpr std::size_t fft_size=65536U;
    static constexpr std::array<double,2> frequencies{50.0,60.0};
    std::size_t support;
    std::array<std::size_t,3> starts{};
    std::size_t count{1};
    [[nodiscard]] static std::optional<RpOfflineScanH1Policy> make(
        std::int64_t rate,std::int64_t frames) noexcept {
        if(rate<1000||rate>192000||frames<3||
           static_cast<std::uint64_t>(frames)>(std::numeric_limits<std::size_t>::max)())return {};
        const auto length=std::min<std::int64_t>(frames,static_cast<std::int64_t>(fft_size));
        if(length<(rate+4)/5)return {};
        RpOfflineScanH1Policy out{static_cast<std::size_t>(length)};
        // Observe first, middle and last disjoint supports when available.
        // No claim about the unmeasured intervals. Keep initial support
        // last in execution order for the existing H1 readback contract.
        const auto n=static_cast<std::size_t>(frames);
        if(n/out.support>=3U){
            out.starts={(n-out.support)/2U,n-out.support,0U};out.count=3U;
        }else if(n/out.support>=2U){
            out.starts={n-out.support,0U,0U};out.count=2U;
        }
        return out;
    }
};
}
