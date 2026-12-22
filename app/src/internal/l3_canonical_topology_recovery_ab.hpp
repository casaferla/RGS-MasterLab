#pragma once
#include "l3_canonical_native_bank.hpp"
#include "l3_canonical_fresh_conformance.hpp"
#include <string>
#include <vector>

namespace rgsml::app::l3_automatch::canonical {
// A small factorial diagnostic, not a new solver. Same analytically
// derived payloads and same captured Fixed in both PEQ placements.
struct OrdinaryTopologyWitness final {
    std::string name;
    std::optional<NativeDraftQualification> measured;
    std::optional<NativeDraftQualification> fresh;
    bool fresh_conforming{};
    std::string unavailable;
    [[nodiscard]] constexpr bool authorizes_apply()const noexcept{return false;}
};
[[nodiscard]] inline std::vector<OrdinaryTopologyWitness> run_ordinary_topology_recovery_ab(
    const Baseline& baseline,const m10_frozen::P2NativeProductWorkerScope& owners,
    const OriginalPreparedReferenceNativeFacts& originals,const m11_frozen::NativeFixedPopulation& fixed,
    const ProductNativeOnePassSpec& spec,const std::string& generation,
    const m08_frozen::AmountConfig& amount,const std::array<bool,4>& requested,double independent_ceiling,
    bool file_based_lra_policy_attested,m09_frozen::NativeOwnerAllocations::AllocateUuid allocate,
    std::span<const core::Uuid> project_ids,const std::atomic<bool>* cancellation=nullptr) {
    std::vector<OrdinaryTopologyWitness> result;
    for(const char* name:{"merged-peq","split-peq","merged-peq-late-gain-p2","split-peq-late-gain-p2"})
        result.push_back({name,{},{},false,{}});
    const auto unavailable=[&](const char* reason) {
        for(auto& row:result)row.unavailable=reason;
        return result;
    };
    const auto stopped=[&](){return cancellation&&cancellation->load(std::memory_order_acquire);};
    if(stopped()||!allocate||!baseline.inventory.usable()||baseline.inventory.has_p2()||
       baseline.bindings.size()!=6U||!file_based_lra_policy_attested)
        return unavailable("unsupported-fixed-or-cancelled");
    const auto bank=derive_canonical_native_bank(baseline,owners,originals,fixed,spec,generation,
        amount,requested,independent_ceiling,allocate,project_ids);
    if(!bank||bank->tonal.empty()||bank->spectral.empty()||bank->side.empty())
        return unavailable("no-comparable-three-role-seed");
    const auto& tonal=bank->tonal.front().payload;
    const auto& side=bank->side.front().payload;
    const auto& dynamic=bank->spectral.front().payload;
    std::vector<dsp::EqBandParameters> bands(tonal.bands().begin(),tonal.bands().end());
    bands.insert(bands.end(),side.bands().begin(),side.bands().end());
    const auto merged=dsp::ParametricEqParameters::create(std::move(bands));
    if(!merged)return unavailable("combined-eq-payload-invalid");
    const auto make_id=[&]()->std::optional<dsp::ModuleInstanceId>{
        const auto id=dsp::ModuleInstanceId::from_uuid(allocate());
        if(!id)return {};
        return *id.value();
    };
    const auto eq1=make_id(),deq=make_id(),eq2=make_id(),gain=make_id(),p2=make_id();
    if(!eq1||!deq||!eq2||!gain||!p2)return unavailable("instance-allocation-failed");
    const auto terminal=m09_frozen::default_native_owned_p2_seed(independent_ceiling);
    for(std::size_t index=0;index<result.size();++index) {
        auto& row=result[index];
        const bool split=(index%2U)!=0U, loudness=index>=2U;
        if(stopped()){row.unavailable="cancelled";continue;}
        if(loudness&&(!bank->gain||!terminal||!baseline.registry->has_factory("rgsml.dsp.streaming-true-peak-limiter"))){
            row.unavailable="late-gain-or-limiter-unavailable";continue;
        }
        // Preserve every base node and insert typed additions at fixed
        // original gaps. Only the location of the SIDE bands changes.
        std::vector<OrdinaryAddition> additions{
            {2U,*eq1,"rgsml.dsp.parametric-eq",split?tonal:*merged.value()},
            {3U,*deq,"rgsml.dsp.dynamic-eq",dynamic}};
        if(split)additions.push_back({3U,*eq2,"rgsml.dsp.parametric-eq",side});
        if(loudness){
            additions.push_back({6U,*gain,"rgsml.dsp.gain",bank->gain->payload});
            additions.push_back({6U,*p2,"rgsml.dsp.streaming-true-peak-limiter",terminal->payload});
        }
        const auto job=NativeDraftJob::create_additions(baseline,additions,owners,project_ids);
        if(!job){row.unavailable="topology-not-admitted";continue;}
        row.measured=qualify_native_draft(*job,owners,originals,fixed,spec,generation,amount,
            requested,independent_ceiling,file_based_lra_policy_attested,cancellation);
        if(!row.measured){row.unavailable="measurement-unavailable";continue;}
        if(!row.measured->admissible_diagnostic()){row.unavailable="measured-safety-rejected";continue;}
        row.fresh=qualify_native_draft(*job,owners,originals,fixed,spec,generation,amount,
            requested,independent_ceiling,file_based_lra_policy_attested,cancellation,QualificationPass::fresh_replay);
        row.fresh_conforming=row.fresh&&compare_fresh_canonical_evidence(*row.measured,*row.fresh).native_numerical_evidence_passed();
        if(!row.fresh_conforming)row.unavailable="fresh-conformance-failed";
    }
    return result;
}
} // namespace rgsml::app::l3_automatch::canonical
