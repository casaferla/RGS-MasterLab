#pragma once
#include "l3_canonical_fresh_conformance.hpp"
namespace rgsml::app::l3_automatch::canonical {
// A fresh full-resource render, not M10 PCM or cached measurements.
// It verifies an isolated ordinary draft; actual post-Apply publication
// and formal M13/QTP approval remain separate future gates.
class FreshNativeReplay final {
public:
    [[nodiscard]] static std::optional<FreshNativeReplay> execute(
        const Baseline& baseline,const CandidateDraft& candidate,const NativeDraftQualification& accepted,
        const m10_frozen::P2NativeProductWorkerScope& owners,const OriginalPreparedReferenceNativeFacts& originals,
        const m11_frozen::NativeFixedPopulation& fixed,const ProductNativeOnePassSpec& spec,
        const std::string& generation,const m08_frozen::AmountConfig& amount,
        const std::array<bool,4>& requested,double independent_ceiling,
        bool file_based_lra_policy_attested,const std::atomic<bool>* cancellation=nullptr) {
        const auto cancelled=[&](){return cancellation&&cancellation->load(std::memory_order_acquire);};
        if(cancelled()||!file_based_lra_policy_attested||!accepted.admissible_diagnostic()||
           accepted.pass!=QualificationPass::candidate||accepted.candidate_identity!=candidate.candidate_identity)return {};
        const auto job=NativeDraftJob::recreate(baseline,candidate,owners);
        if(!job)return {};
        const auto context=qualification_context(owners,fixed,generation,amount,requested,independent_ceiling);
        const auto expected=qualification_ticket(*job,owners,generation,fixed.exact_fixed_ticket);
        if(!context||!accepted.context||!accepted.context->matches(*context)||
           !expected||accepted.ticket!=*expected)return {};
        auto fresh=qualify_native_draft(*job,owners,originals,fixed,spec,generation,amount,requested,
            independent_ceiling,file_based_lra_policy_attested,cancellation,QualificationPass::fresh_replay);
        const auto ticket=qualification_ticket(*job,owners,generation,fixed.exact_fixed_ticket,QualificationPass::fresh_replay);
        if(!fresh||cancelled()||!job->still_current(owners)||!ticket||fresh->ticket!=*ticket)return {};
        auto check=compare_fresh_canonical_evidence(accepted,*fresh);
        return FreshNativeReplay{std::move(*fresh),std::move(check)};
    }
    [[nodiscard]] const NativeDraftQualification& evidence()const noexcept{return evidence_;}
    [[nodiscard]] const FreshConformance& conformance()const noexcept{return conformance_;}
    [[nodiscard]] constexpr bool authorizes_apply()const noexcept{return false;}
    [[nodiscard]] constexpr bool authorizes_verified()const noexcept{return false;}
private:
    FreshNativeReplay(NativeDraftQualification evidence,FreshConformance check):
        evidence_(std::move(evidence)),conformance_(std::move(check)){}
    NativeDraftQualification evidence_;
    FreshConformance conformance_;
};
} // namespace rgsml::app::l3_automatch::canonical
