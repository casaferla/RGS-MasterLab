#pragma once
#include <atomic>
#include <cmath>
#include <cstddef>
#include <optional>
#include <span>

namespace rgsml::dsp::internal {
// IO1 observation geometry is intentionally distinct from the IK1/IK2
// disjoint executable-record index. Hypotheses may overlap, never merge.
// One explicit channel; no actual carrier, causal evidence or authority.
struct ImpulseObservationHypothesis final {
    std::size_t begin,end;
};
struct ImpulseObservationWork final {
    std::size_t hypotheses,residual_terms;
};
[[nodiscard]] inline std::optional<ImpulseObservationWork>
impulse_observation_preflight(std::span<const double> input,
    std::span<const ImpulseObservationHypothesis> hypotheses,
    std::size_t count_cap,std::size_t residual_cap,
    const std::atomic<bool>* cancellation=nullptr) noexcept
{
    const auto stopped=[cancellation]{
        return cancellation&&cancellation->load(std::memory_order_acquire);
    };
    if(stopped()||input.empty()||count_cap==0||residual_cap==0||
       hypotheses.size()>count_cap)return {};
    for(const double sample:input)if(stopped()||!std::isfinite(sample))return {};
    std::size_t terms=0;
    for(std::size_t i=0;i<hypotheses.size();++i){
        if(stopped())return {};
        const auto h=hypotheses[i];
        if(h.begin==0||h.end<=h.begin||h.end>=input.size())return {};
        if(i!=0){
            const auto prior=hypotheses[i-1];
            if(h.begin<prior.begin||(h.begin==prior.begin&&h.end<=prior.end))return {};
        }
        const auto length=h.end-h.begin;
        if(length>residual_cap-terms)return {};
        terms+=length;
    }
    if(stopped())return {};
    return ImpulseObservationWork{hypotheses.size(),terms};
}
}
