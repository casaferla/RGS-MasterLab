#pragma once
#include "l3_native_trial_role_mask.hpp"
#include "l3_m10_frozen_target_objective.hpp"
#include <cstdint>
#include <optional>
#include <cmath>
namespace rgsml::app::l3_automatch {
struct TrialQualityBucket final {
    std::uint32_t observations{},measured{};
    std::array<std::uint32_t,6> reasons{};
    std::array<std::uint32_t,4> refusal_stages{};
    std::array<std::uint32_t,7> authoritative_reasons{};
    std::array<std::optional<double>,4> best_domain_loss{};
    void observe(std::size_t reason,bool complete,
        const std::optional<m10_frozen::TargetCost>& target,std::size_t refusal_stage=0,
        std::optional<std::size_t> authoritative_reason={}) noexcept {
        ++observations;
        if(reason<reasons.size())++reasons[reason];
        if(!complete){
            if(refusal_stage<refusal_stages.size())++refusal_stages[refusal_stage];
            if(authoritative_reason&&*authoritative_reason<authoritative_reasons.size())
                ++authoritative_reasons[*authoritative_reason];
            return;
        }
        ++measured;
        if(!target||!target->valid_measured())return;
        for(std::size_t d=0;d<best_domain_loss.size();++d){
            const auto v=target->domain_loss[d];
            if(v&&std::isfinite(*v)&&*v>=0&&(!best_domain_loss[d]||*v<*best_domain_loss[d]))
                best_domain_loss[d]=v;
        }
    }
};
// Buckets overlap: a multi-module graph belongs to multiple buckets.
// Best per-domain observations may come from different trials and are
// NOT a valid combined candidate, causality measure or new solver score.
struct NativeTrialQualityAudit final {
    TrialQualityBucket all,unknown_graph;
    std::array<TrialQualityBucket,8> with_role,without_role;
    void observe(const std::optional<TrialRoleMask>& mask,std::size_t reason,
        bool complete,const std::optional<m10_frozen::TargetCost>& target,std::size_t refusal_stage=0,
        std::optional<std::size_t> authoritative_reason={}) noexcept {
        all.observe(reason,complete,target,refusal_stage,authoritative_reason);
        if(!mask){unknown_graph.observe(reason,complete,target,refusal_stage,authoritative_reason);return;}
        for(std::size_t r=0;r<mask->size();++r)
            ((*mask)[r]?with_role[r]:without_role[r]).observe(reason,complete,target,refusal_stage,authoritative_reason);
    }
};
} // namespace rgsml::app::l3_automatch
