#pragma once
#include "l3_canonical_coordinate.hpp"
namespace rgsml::app::l3_automatch::canonical {
struct CoordinateInventory final {
    m10_frozen::ExactCacheBytes center_identity;
    std::int64_t sample_rate{};
    std::vector<CoordinateBinding> bindings;
};
[[nodiscard]] inline bool same_coordinate(const CoordinateRequest& a,const CoordinateRequest& b) noexcept {
    return a.instance==b.instance&&a.field==b.field&&a.band==b.band;
}
[[nodiscard]] inline std::optional<CoordinateInventory> coordinate_inventory(
    const Baseline& baseline,const CandidateDraft& center,
    std::span<const CoordinateRequest> requests,std::int64_t sample_rate) {
    if(requests.empty()||requests.size()>m10_frozen::kMaxActiveCoordinates||
       !exact_draft_current(baseline,center,baseline.chain,baseline.bindings))return {};
    CoordinateInventory out{center.candidate_identity,sample_rate,{}};
    out.bindings.reserve(requests.size());
    for(const auto& request:requests){
        if(std::any_of(out.bindings.begin(),out.bindings.end(),[&](const auto& x){
            return same_coordinate(request,x.request);}))return {};
        const auto bound=bind_coordinate(center,request,sample_rate);
        if(!bound)return {};
        out.bindings.push_back(*bound);
    }
    return out;
}
} // namespace rgsml::app::l3_automatch::canonical
