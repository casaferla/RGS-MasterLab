#pragma once
#include "l3_canonical_qualification_context.hpp"
#include "l3_native_candidate_safety_audit.hpp"
#include "l3_m11_shadow_protection_ledger.hpp"
#include "l3_m10_original_definition_authority.hpp"
#include "l3_m10_authoritative_candidate_cost.hpp"
#include "l3_m08_native_gold_proximity.hpp"
#include "l3_native_binding_residual_audit.hpp"
#include "l3_native_component_residuals.hpp"
#include "offline_pcm_digest_qt.hpp"
namespace rgsml::app::l3_automatch::canonical {
enum class NativeTonalRetention { none, mean_psd };
struct NativeDraftQualification final {
    m10_frozen::ExactCacheBytes candidate_identity;
    std::string ticket;
    m10_frozen::TargetCost target;
    m08_frozen::NativeProximityPopulationResult proximity;
    NativeCandidateSafetyAudit safety;
    BindingResiduals residuals;
    std::vector<NativeComponentResidual> components{};
    std::vector<m08_frozen::AuthenticatedPairSlot> native_population{};
    std::optional<double> full_m16_peak{},independent_ceiling{};
    std::optional<QualificationContext> context{};
    QualificationPass pass{QualificationPass::candidate};
    // Fresh-only digest of the very PCM measured by the native analyzers.
    // No additional render and no hashing of every exploratory trial.
    std::string fresh_pcm_sha256{};
    std::shared_ptr<const m11_frozen::ProtectionShadow> protection_shadow{};
    // Research opt-in: compact mean PSD of the actual measured candidate.
    // No PCM, correlation history or per-frame spectral matrix.
    std::shared_ptr<const analysis::TonalStereoAnalysisResult> measured_tonal_spectrum{};
    // Native M19 observation, not a new receipt authority or ranking key.
    std::optional<double> integrated_lufs{};
    [[nodiscard]] bool admissible_diagnostic()const noexcept {
        return target.valid_measured()&&proximity.canonical_population_current&&safety.passes();
    }
    [[nodiscard]] constexpr bool authorizes_apply()const noexcept{return false;}
};
// Actual native analysis and full P/G/F binding on the unchanged ordinary
// IDs. This is diagnostic Jtarget, not a production M10 ranking key:
// canonical R/C/coordinate-policy ownership and M13 remain separate gates.
[[nodiscard]] inline std::optional<NativeDraftQualification> qualify_native_draft(
    const NativeDraftJob& job,const m10_frozen::P2NativeProductWorkerScope& owners,
    const OriginalPreparedReferenceNativeFacts& originals,
    const m11_frozen::NativeFixedPopulation& fixed,ProductNativeOnePassSpec spec,
    const std::string& generation,const m08_frozen::AmountConfig& amount,
    const std::array<bool,4>& requested,double independent_ceiling,
    bool file_based_lra_policy_attested,const std::atomic<bool>* cancellation=nullptr,
    QualificationPass pass=QualificationPass::candidate,std::string* failure_detail=nullptr,
    NativeTonalRetention retention=NativeTonalRetention::none)
{
    if(failure_detail)failure_detail->clear();
    const auto refuse=[&](std::string reason)->std::optional<NativeDraftQualification>{
        if(failure_detail)*failure_detail=reason;
        return {};
    };
    if(retention!=NativeTonalRetention::none&&retention!=NativeTonalRetention::mean_psd)return refuse("retention_policy");
    if(!job.still_current(owners)||!original_pair_matches_product_owner(originals,owners.current_owner)||
       (cancellation&&cancellation->load(std::memory_order_acquire)))return refuse("owner_or_original_pair");
    const auto context=qualification_context(owners,fixed,generation,amount,requested,independent_ceiling);
    if(!context)return refuse("qualification_context");
    const auto empty=dsp::ProcessingChain::restore(*owners.frozen_registry,
        {dsp::ProcessingStage::MASTER,dsp::ChainSegment::REF_LINKED},1U,{});
    if(!empty)return refuse("empty_linked_graph");
    const auto fixed_job=M10P2RealNativeProductJob::create_preserving_user_terminal(
        owners.current_owner,owners.current_prepared,owners.frozen_registry,
        owners.frozen_manual,owners.frozen_manual_bindings,*empty.value(),{},
        fixed.exact_fixed_ticket,owners.maximum_block_frames,true);
    if(!fixed_job||fixed.exact_fixed_graph_content.empty()||
       fixed_job.value()->exact_fixed_graph_content()!=
           std::optional<m10_frozen::ExactCacheBytes>{fixed.exact_fixed_graph_content})return refuse("fixed_graph_identity");
    const auto ticket=qualification_ticket(job,owners,generation,fixed.exact_fixed_ticket,pass);
    if(!ticket)return refuse("trial_ticket");
    auto definitions=m10_frozen::resolve_original_definitions_from_fixed(
        fixed,originals,owners.current_owner,generation,*ticket);
    if(!definitions)return refuse("definition_authority");
    const auto assessed=m11_frozen::assess_native_fixed_targets(fixed,amount,requested);
    if(!assessed.valid_current||assessed.all_requested_targets_met)return refuse("fixed_target_assessment");
    const auto rate=owners.current_prepared->view().format().sample_rate().value();
    if(rate<=0||!bind_product_native_fft_metadata(spec,static_cast<std::uint32_t>(rate))||
       !bind_original_pair_profile_common(spec,originals))return refuse("native_spec");
    spec.retain_native_spectral_energy=false;
    std::uint32_t activity_mask=0U;
    if(spec.candidate_activity) {
        const auto nodes=job.candidate().chain.instances();
        const auto before=owners.frozen_manual.instances();
        // Same activity semantics for both fixed slots and added instances.
        // Match by stable identity, not a row number shifted by insertion.
        for(std::size_t i=0;i<nodes.size();++i) {
            const auto prior=std::find_if(before.begin(),before.end(),[&](const auto& n){
                return n.instance_id()==nodes[i].instance_id();
            });
            if(prior==before.end()){
                if(nodes[i].active())activity_mask|=candidate_activity_for_payload(
                    nodes[i].module_type_id(),job.candidate().bindings[i].parameters);
                continue;
            }
            const auto index=static_cast<std::size_t>(prior-before.begin());
            if(nodes[i].user_bypass()!=prior->user_bypass()||
               job.candidate().bindings[i].parameters!=owners.frozen_manual_bindings[index].parameters)
                activity_mask|=candidate_activity_for_edit(nodes[i].module_type_id(),
                    owners.frozen_manual_bindings[index].parameters,prior->active(),
                    job.candidate().bindings[i].parameters,nodes[i].active());
        }
    }
    const CandidateActivity::Scope activity{spec.candidate_activity,activity_mask};
    auto observed=measure_real_product_candidate_once(job,std::move(spec),cancellation);
    if(!observed||!observed.value()->exact_full_resource_m16||
       (cancellation&&cancellation->load(std::memory_order_acquire)))return refuse("render_analysis_or_m16");
    std::string freshDigest;
    if(pass==QualificationPass::fresh_replay) {
        freshDigest=rgsml::app::internal::native_pcm_sha256(observed.value()->actual.rendered.view()).toStdString();
        if(freshDigest.size()!=64U||(cancellation&&cancellation->load(std::memory_order_acquire)))return refuse("fresh_pcm_digest");
    }
    auto peak=std::move(*observed.value()->exact_full_resource_m16);
    M10P2FullNativeEvidence measured{std::move(*observed.value()),std::move(peak)};
    const auto candidate_owner=native_product_candidate_identity(owners.current_owner,*ticket);
    const auto bound=m10_frozen::bind_p2_original_native_triple_from_independent_full_pair(
        std::move(*definitions),originals,measured,candidate_owner,
        static_cast<std::int64_t>(measured.native.exact_observed_active_frames),file_based_lra_policy_attested);
    if(!bound.fragments)return refuse("native_triple_bindings");
    m07_frozen::ExactTwentySevenFeatureAssembler assembler{generation,true};
    const auto admission=m07_frozen::collect_existing_m05m06_native_fragments(assembler,*bound.fragments);
    if(admission.status!=m07_frozen::NativeFragmentAdmission::accepted_complete)return refuse("native_fragment_admission");
    const auto population=assembler.complete_canonical_population();
    if(!population)return refuse("native_population");
    std::string target_refusal;
    auto target=m10_frozen::diagnostic_native_target_loss(fixed,*population,amount,assessed.corrective,
        failure_detail?&target_refusal:nullptr);
    auto proximity=m08_frozen::measure_native_gold_proximity(*population,requested,true);
    auto safety=audit_native_candidate_safety(fixed,originals,measured,candidate_owner,*population,
        amount,independent_ceiling);
    const auto residuals=native_binding_residuals(fixed,*population,amount,assessed.corrective);
    if(!target.valid_measured())return refuse("native_target_cost: "+target_refusal);
    if(!proximity.canonical_population_current)return refuse("native_proximity_population");
    if(!residuals)return refuse("native_binding_residuals");
    if(cancellation&&cancellation->load(std::memory_order_acquire))return refuse("cancelled");
    const auto components=native_component_residuals(fixed,*population,amount,assessed.corrective,*residuals);
    if(!components||(cancellation&&cancellation->load(std::memory_order_acquire)))return refuse("native_component_residuals_or_cancelled");
    const auto shadow=m11_frozen::native_protection_shadow(fixed,*population,amount);
    // Shadow is evidence only. Keep strict admission unchanged even if
    // shadow diagnostics are unavailable or fail to reconcile.
    const auto shadow_evidence=shadow&&shadow->strict==safety.protected_k.is_admissible()?
        std::make_shared<const m11_frozen::ProtectionShadow>(*shadow):nullptr;
    std::shared_ptr<const analysis::TonalStereoAnalysisResult> spectrum;
    if(retention==NativeTonalRetention::mean_psd&&pass==QualificationPass::candidate){
        const auto& actual=measured.native.actual.tonal;
        if(actual.spectrum_state==analysis::TonalStereoMetricState::AVAILABLE&&
           actual.selected_spectral_windows>0U&&!actual.mean_linear_psd.empty()){
            analysis::TonalStereoAnalysisResult compact;
            compact.scope_begin_frame=actual.scope_begin_frame;
            compact.scope_frame_count=actual.scope_frame_count;
            compact.sample_rate_hz=actual.sample_rate_hz;
            compact.channel_count=actual.channel_count;
            compact.frame_domain=actual.frame_domain;
            compact.complete_spectral_windows=actual.complete_spectral_windows;
            compact.selected_spectral_windows=actual.selected_spectral_windows;
            compact.spectral_all_frames_fallback=actual.spectral_all_frames_fallback;
            compact.spectrum_state=actual.spectrum_state;
            compact.mean_linear_psd=actual.mean_linear_psd;
            compact.primary_bands_1_12=actual.primary_bands_1_12;
            spectrum=std::make_shared<const analysis::TonalStereoAnalysisResult>(std::move(compact));
        }
    }
    return NativeDraftQualification{job.candidate().candidate_identity,*ticket,
        std::move(target),std::move(proximity),std::move(safety),*residuals,*components,*population,
        measured.m16_actual_p2_output.global_linear_peak(),independent_ceiling,*context,pass,std::move(freshDigest),shadow_evidence,std::move(spectrum),
        measured.native.actual.levels.integrated_lufs.db};
}
} // namespace rgsml::app::l3_automatch::canonical
