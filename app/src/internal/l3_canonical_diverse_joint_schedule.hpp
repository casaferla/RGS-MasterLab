#pragma once
#include "l3_canonical_joint_requests.hpp"

namespace rgsml::app::l3_automatch::canonical {
// Dynamics processors have different temporal/spectral roles. A joint
// hypothesis is permitted only from separately available seed payloads.
[[nodiscard]] inline std::optional<SeedRequest> mixed_dynamics_request(
    const Baseline& baseline,const m09_frozen::NativeFamilySeedBank& bank,
    const DomainSeedRequests& requests,const SeedPermissions& permissions) {
    namespace m=m09_frozen;
    SeedRequest result;
    std::array<bool,3> used{};
    for(const auto& req:requests[1]) {
        const auto& f=req.family;
        const std::array<bool,3> roles{f.spectral_dynamic_eq_prefix!=0U,
            f.macro!=m::MacroMode::none,f.micro!=m::MicroMode::none};
        if(std::count(roles.begin(),roles.end(),true)!=1||
           f.tonal_eq_prefix||f.stereo_side_eq_prefix||f.stereo_mode_index||f.loudness!=m::LoudnessMode::none||
           !canonical_seed_family(baseline,bank,f,permissions,req.gain_destination,req.allow_combined_stereo_hypothesis))continue;
        if(roles[0]&&!used[0]){result.family.spectral_dynamic_eq_prefix=f.spectral_dynamic_eq_prefix;used[0]=true;}
        if(roles[1]&&!used[1]){result.family.macro=f.macro;used[1]=true;}
        if(roles[2]&&!used[2]){result.family.micro=f.micro;used[2]=true;}
    }
    if(std::count(used.begin(),used.end(),true)<2||
       !canonical_seed_family(baseline,bank,result.family,permissions))return {};
    return result;
}
// Separate research policy: put individual domain hypotheses first,
// then a joint and mixed dynamics proposal, then pairwise combinations.
// All remain subject to exact graph deduplication and the same seed cap.
[[nodiscard]] inline std::optional<std::vector<SeedRequest>> diverse_joint_seed_schedule(
    const Baseline& baseline,const m09_frozen::NativeFamilySeedBank& bank,
    const DomainSeedRequests& requests,const SeedPermissions& permissions,
    const std::array<std::size_t,4>& domain_order={0U,1U,2U,3U}) {
    auto ordered=schedule_domain_requests(requests,domain_order);
    if(!ordered)return {};
    const auto first_round=static_cast<std::size_t>(std::count_if(requests.begin(),requests.end(),
        [](const auto& items){return !items.empty();}));
    std::vector<SeedRequest> joint;
    if(const auto all=first_joint_domain_request(baseline,bank,requests,permissions))joint.push_back(*all);
    if(const auto dynamics=mixed_dynamics_request(baseline,bank,requests,permissions))joint.push_back(*dynamics);
    // Rotate pairs so the first domain does not monopolize every pair.
    constexpr std::array<std::array<std::size_t,2>,6> positions{{
        {{0U,1U}},{{2U,3U}},{{0U,2U}},{{1U,3U}},{{0U,3U}},{{1U,2U}}
    }};
    for(const auto& pair:positions) {
        std::array<bool,4> selected{};
        selected[domain_order[pair[0]]]=true;selected[domain_order[pair[1]]]=true;
        if(const auto candidate=first_joint_domain_request(baseline,bank,requests,permissions,selected))
            joint.push_back(*candidate);
    }
    if(joint.size()>800U-ordered->size())return {};
    ordered->insert(ordered->begin()+static_cast<std::ptrdiff_t>(first_round),joint.begin(),joint.end());
    return ordered;
}
} // namespace rgsml::app::l3_automatch::canonical
