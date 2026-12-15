#pragma once
#include "../../../dsp/src/internal/dehum_reference_impact.hpp"
#include <limits>

namespace rgsml::app::internal {
// Explicit independent AP1 study limits, never defaults or risk
// authority. Exact copy retained with the request and exposed to the
// existing live-authority callback. No new persistent policy identity.
struct DehumAP2ImpactPolicy final {
    bool independently_bound;
    std::vector<dsp::internal::DehumReferenceImpactScale> scales;
    double global_peak;
    std::size_t window_cap,sample_cap;
    // Conservative payload accounting for the actual AP1 geometry and
    // retained result rows. The caller must separately admit overhead.
    [[nodiscard]] std::optional<std::uint64_t> scratch_bytes(
        std::size_t frames,std::size_t channels)const noexcept
    {
        using namespace dsp::internal;
        using B=std::uint64_t;
        constexpr B max=(std::numeric_limits<B>::max)();
        if(!independently_bound||!frames||(channels!=1&&channels!=2)||
           scales.empty()||!window_cap||!sample_cap||
           !std::isfinite(global_peak)||global_peak<0.||frames>sample_cap/channels)return {};
        std::size_t total=0;
        for(const auto& scale:scales){
            if(!scale.hop||scale.hop>scale.length||!std::isfinite(scale.peak_limit)||
               scale.peak_limit<0.||!std::isfinite(scale.mean_square_limit)||
               scale.mean_square_limit<0.)return {};
            const auto count=1+(frames-1)/scale.hop;
            if(count>window_cap-total)return {};
            total+=count;
        }
        const B perWindow=sizeof(DehumReferenceImpactWindow)+
            static_cast<B>(channels)*sizeof(DehumReferenceImpactRow);
        // Include policy/geometry scale copies, independently of the
        // existing provisional per-job non-payload margin.
        constexpr B perScale=4U*sizeof(DehumReferenceImpactScale);
        if(scales.size()>max/perScale)return {};
        const B scaleBytes=static_cast<B>(scales.size())*perScale;
        if(total>(max-scaleBytes)/perWindow)return {};
        return static_cast<B>(total)*perWindow+scaleBytes;
    }
};
}
