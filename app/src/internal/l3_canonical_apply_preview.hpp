#pragma once
#include "l3_canonical_direct_endpoint_scope.hpp"
#include "l3_canonical_legacy_retirement.hpp"
#include "l3_canonical_fresh_native_replay.hpp"
namespace rgsml::app::l3_automatch::canonical {
// Future atomic transaction inputs; no ProjectSession or transport
// mutation here. Both prior graphs are retained for revalidation and
// eventual rollback. No M12 materialization or QTP release receipt.
class ApplyPreview final {
public:
    [[nodiscard]] static std::optional<ApplyPreview> stage(
        const Baseline& baseline,const CandidateDraft& candidate,const NativeDraftQualification& accepted,
        const FreshNativeReplay& fresh,const m10_frozen::P2NativeProductWorkerScope& owners,
        const m11_frozen::NativeFixedPopulation& fixed,const std::string& generation,
        const m08_frozen::AmountConfig& amount,const std::array<bool,4>& requested,double independent_ceiling,
        const dsp::ProcessingChain& linked,std::span<const dsp::ModuleExecutionBinding> linked_bindings,
        const SeedPermissions& permissions,bool explicitly_allow_retirement,bool direct_endpoint=false) {
        if(!delta_permitted(baseline,candidate,permissions)||!fresh.conformance().native_numerical_evidence_passed()||
           fresh.evidence().fresh_pcm_sha256.size()!=64U||
           !std::all_of(fresh.evidence().fresh_pcm_sha256.begin(),fresh.evidence().fresh_pcm_sha256.end(),
               [](char ch){return (ch>='0'&&ch<='9')||(ch>='a'&&ch<='f');}))return {};
        if(direct_endpoint) {
            const auto gate=m11_frozen::assess_native_fixed_targets(fixed,amount,requested);
            if(!gate.valid_current||gate.all_requested_targets_met||
               !direct_endpoint_candidate_permitted(baseline,candidate,permissions,gate.corrective))return {};
        }
        const auto job=NativeDraftJob::recreate(baseline,candidate,owners);
        const auto context=qualification_context(owners,fixed,generation,amount,requested,independent_ceiling);
        if(!job||!context||!accepted.context||!accepted.context->matches(*context)||
           !fresh.evidence().context||!fresh.evidence().context->matches(*context)||
           accepted.candidate_identity!=candidate.candidate_identity||
           fresh.evidence().candidate_identity!=candidate.candidate_identity)return {};
        const auto accepted_ticket=qualification_ticket(*job,owners,generation,fixed.exact_fixed_ticket);
        const auto fresh_ticket=qualification_ticket(*job,owners,generation,fixed.exact_fixed_ticket,QualificationPass::fresh_replay);
        if(!accepted_ticket||!fresh_ticket||accepted.ticket!=*accepted_ticket||fresh.evidence().ticket!=*fresh_ticket||
           !compare_fresh_canonical_evidence(accepted,fresh.evidence()).native_numerical_evidence_passed())return {};
        const bool expanded=candidate.chain.instances().size()>baseline.chain.instances().size();
        auto delta=expanded?std::optional<std::vector<SlotDelta>>{std::vector<SlotDelta>{}}:draft_delta(baseline,candidate);
        auto additions=expanded?reconstruct_ordinary_additions(baseline.registry,baseline.chain,baseline.bindings,
            candidate.chain,candidate.bindings):std::optional<std::vector<OrdinaryAddition>>{std::vector<OrdinaryAddition>{}};
        auto retirement=stage_legacy_retirement(baseline.registry,linked,linked_bindings,explicitly_allow_retirement);
        if(!delta||!additions||!retirement)return {};
        // A linked instance must never alias the ordinary module that
        // survives the candidate transaction, even if payloads coincide.
        for(const auto& ordinary:candidate.chain.instances())
            for(const auto& prior_linked:retirement->previous.instances())
                if(ordinary.instance_id()==prior_linked.instance_id())return {};
        if(!expanded){
            const auto reconstructed=reconstruct_delta(baseline,*delta);
            if(!reconstructed||reconstructed->candidate_identity!=candidate.candidate_identity)return {};
        }
        return ApplyPreview{baseline,candidate,std::move(*delta),std::move(*additions),std::move(*retirement),*context,fresh.evidence().fresh_pcm_sha256,direct_endpoint};
    }
    [[nodiscard]] bool still_current(const m10_frozen::P2NativeProductWorkerScope& owners,
        const m11_frozen::NativeFixedPopulation& fixed,const std::string& generation,
        const m08_frozen::AmountConfig& amount,const std::array<bool,4>& requested,double ceiling,
        const dsp::ProcessingChain& linked,std::span<const dsp::ModuleExecutionBinding> bindings)const {
        const auto context=qualification_context(owners,fixed,generation,amount,requested,ceiling);
        return context&&context_.matches(*context)&&
            NativeDraftJob::recreate(baseline_,candidate_,owners).has_value()&&retirement_.matches(linked,bindings);
    }
    // A caller preparing a future transaction must recheck current
    // consent in addition to the snapshot identities. Historical consent
    // at stage() does not survive revocation.
    [[nodiscard]] bool transaction_preflight_current(
        const m10_frozen::P2NativeProductWorkerScope& owners,
        const m11_frozen::NativeFixedPopulation& fixed,const std::string& generation,
        const m08_frozen::AmountConfig& amount,const std::array<bool,4>& requested,double ceiling,
        const dsp::ProcessingChain& linked,std::span<const dsp::ModuleExecutionBinding> bindings,
        const SeedPermissions& permissions,bool explicitly_allow_retirement)const {
        if(direct_endpoint_) {
            const auto gate=m11_frozen::assess_native_fixed_targets(fixed,amount,requested);
            if(!gate.valid_current||gate.all_requested_targets_met||
               !direct_endpoint_candidate_permitted(baseline_,candidate_,permissions,gate.corrective))return false;
        }
        return still_current(owners,fixed,generation,amount,requested,ceiling,linked,bindings)&&
            delta_permitted(baseline_,candidate_,permissions)&&
            (retirement_.previous.instances().empty()||explicitly_allow_retirement);
    }
    // Even an identical baseline graph must not borrow a different
    // prepared resource, owner generation or render block geometry.
    [[nodiscard]] bool render_owner_matches(
        const m10_frozen::P2NativeProductWorkerScope& owners)const {
        return owners.current_qt_product_epoch_and_m09_m11_attested&&
            context_.owner==owners.current_owner&&context_.prepared==owners.current_prepared&&
            context_.registry==owners.frozen_registry&&context_.maximum_block_frames==owners.maximum_block_frames&&
            NativeDraftJob::recreate(baseline_,candidate_,owners).has_value();
    }
    [[nodiscard]] const CandidateDraft& ordinary()const noexcept{return candidate_;}
    [[nodiscard]] const Baseline& rollback_ordinary()const noexcept{return baseline_;}
    [[nodiscard]] const LegacyRetirement& legacy()const noexcept{return retirement_;}
    [[nodiscard]] const std::vector<SlotDelta>& changes()const noexcept{return delta_;}
    [[nodiscard]] const std::vector<OrdinaryAddition>& additions()const noexcept{return additions_;}
    [[nodiscard]] bool expanded()const noexcept{return !additions_.empty();}
    [[nodiscard]] bool direct_endpoint()const noexcept{return direct_endpoint_;}
    // An existing expanded graph still needs its instance-aware project
    // carrier and editor admission even when this operation adds nothing.
    [[nodiscard]] bool uses_instance_graph()const noexcept {
        return expanded()||!inspect(baseline_.chain,baseline_.bindings).usable();
    }
    [[nodiscard]] const std::string& fresh_pcm_sha256()const noexcept{return fresh_pcm_sha256_;}
    [[nodiscard]] constexpr bool authorizes_apply()const noexcept{return false;}
private:
    ApplyPreview(Baseline baseline,CandidateDraft candidate,std::vector<SlotDelta> delta,
        std::vector<OrdinaryAddition> additions,LegacyRetirement retirement,QualificationContext context,std::string fresh_pcm_sha256,bool direct_endpoint):
        baseline_(std::move(baseline)),candidate_(std::move(candidate)),delta_(std::move(delta)),
        additions_(std::move(additions)),retirement_(std::move(retirement)),context_(std::move(context)),fresh_pcm_sha256_(std::move(fresh_pcm_sha256)),direct_endpoint_(direct_endpoint){}
    Baseline baseline_;CandidateDraft candidate_;std::vector<SlotDelta> delta_;
    std::vector<OrdinaryAddition> additions_;
    LegacyRetirement retirement_;QualificationContext context_;
    std::string fresh_pcm_sha256_;
    bool direct_endpoint_{};
};
} // namespace rgsml::app::l3_automatch::canonical
