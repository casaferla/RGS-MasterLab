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
       !exact_coordinate_draft_current(baseline,center))return {};
    CoordinateInventory out{center.candidate_identity,sample_rate,{}};
    out.bindings.reserve(requests.size());
    for(const auto& request:requests){
        if(std::any_of(out.bindings.begin(),out.bindings.end(),[&](const auto& x){
            return same_coordinate(request,x.request);}))return {};
        // Additions-only candidates may refine their new nodes, never
        // change a retained original node under additive authority.
        if(center.chain.instances().size()>baseline.chain.instances().size()&&
           std::any_of(baseline.bindings.begin(),baseline.bindings.end(),[&](const auto& b){
               return b.instance_id==request.instance;
           }))return {};
        // For a same-size MBEQ reuse only new residual bands may enter
        // the search inventory. Pre-existing user coordinates remain frozen.
        if(center.chain.instances().size()==baseline.chain.instances().size()){
            const auto prior=std::find_if(baseline.bindings.begin(),baseline.bindings.end(),[&](const auto& binding){
                return binding.instance_id==request.instance;
            });
            if(prior!=baseline.bindings.end()){
                if(const auto* eq=std::get_if<dsp::MultiBandEqParameters>(&prior->parameters)){
                    const auto i=static_cast<std::size_t>(prior-baseline.bindings.begin());
                    const bool neutral=baseline.native_mbeq==request.instance&&
                        valid_native_mbeq_neutral_delta(prior->parameters,center.bindings[i].parameters,
                            baseline.chain.instances()[i].user_bypass(),center.chain.instances()[i].user_bypass());
                    if(!request.band||(!neutral&&std::any_of(eq->bands().begin(),eq->bands().end(),[&](const auto& band){
                        return band.band_id()==*request.band;
                    })))return {};
                }
            }
        }
        const auto bound=bind_coordinate(center,request,sample_rate);
        if(!bound)return {};
        out.bindings.push_back(*bound);
    }
    return out;
}
} // namespace rgsml::app::l3_automatch::canonical
