#pragma once
#include "l3_canonical_domain_schedule.hpp"

namespace rgsml::app::l3_automatch::canonical {
// A combined seed is assembled from individually legal domain requests
// and evaluated directly. It does NOT inherit either domain's score.
[[nodiscard]] inline std::optional<SeedRequest> first_joint_domain_request(
    const Baseline& baseline,const m09_frozen::NativeFamilySeedBank& bank,
    const DomainSeedRequests& requests,const SeedPermissions& permissions,
    const std::array<bool,4>& selected_domains={true,true,true,true}) {
    SeedRequest result;
    std::size_t domains=0U;
    for(std::size_t domain=0;domain<requests.size();++domain) {
        if(!selected_domains[domain])continue;
        for(const auto& req:requests[domain]) {
            if(!canonical_seed_family(baseline,bank,req.family,permissions,req.gain_destination,
                req.allow_combined_stereo_hypothesis))continue;
            const auto& f=req.family;
            if(domain==0U)result.family.tonal_eq_prefix=f.tonal_eq_prefix;
            else if(domain==1U){
                result.family.spectral_dynamic_eq_prefix=f.spectral_dynamic_eq_prefix;
                result.family.macro=f.macro;result.family.micro=f.micro;
            }else if(domain==2U){
                result.family.stereo_side_eq_prefix=f.stereo_side_eq_prefix;
                result.family.stereo_mode_index=f.stereo_mode_index;
                result.allow_combined_stereo_hypothesis=req.allow_combined_stereo_hypothesis;
            }else {
                result.family.loudness=f.loudness;result.gain_destination=req.gain_destination;
            }
            ++domains;break;
        }
    }
    if(domains<2U||!canonical_seed_family(baseline,bank,result.family,permissions,
        result.gain_destination,result.allow_combined_stereo_hypothesis))return {};
    return result;
}
[[nodiscard]] inline std::optional<std::vector<SeedRequest>> joint_seed_schedule(
    const Baseline& baseline,const m09_frozen::NativeFamilySeedBank& bank,
    const DomainSeedRequests& requests,const SeedPermissions& permissions,
    const std::array<std::size_t,4>& domain_order={0U,1U,2U,3U}) {
    auto ordered=schedule_domain_requests(requests,domain_order);
    if(!ordered)return {};
    const auto joint=first_joint_domain_request(baseline,bank,requests,permissions);
    if(joint&&ordered->size()<800U) {
        const auto first_round=static_cast<std::size_t>(std::count_if(requests.begin(),requests.end(),
            [](const auto& items){return !items.empty();}));
        ordered->insert(ordered->begin()+static_cast<std::ptrdiff_t>(first_round),*joint);
    }
    return ordered;
}
} // namespace rgsml::app::l3_automatch::canonical
