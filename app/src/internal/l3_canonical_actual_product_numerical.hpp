#pragma once
#include "l3_canonical_actual_product_readback.hpp"

namespace rgsml::app::l3_automatch::canonical {
struct ActualProductNumericalEvidence final {
    std::string ticket,pcm_sha256;
    m13_frozen::M13TwentySevenConformance bindings;
    m13_frozen::FullM08Comparison proximity;
    NativeCandidateSafetyAudit safety;
    double full_m16_peak{};
    m08_frozen::NativeProximityPopulationResult measured_reporting;
    std::int64_t original_pair_ms{},actual_measurement_ms{},original_pair_overlap_us{};
    bool original_pair_dedicated{};
    // Display-only full-domain reporting from the independent actual PCM.
    m08_frozen::NativeProximityPopulationResult global_reporting{};
    [[nodiscard]] bool passes()const noexcept {
        return !ticket.empty()&&pcm_sha256.size()==64U&&
            bindings.complete_passing_evidence()&&proximity.all_required_pass()&&safety.passes()&&
            measured_reporting.canonical_population_current;
    }
    [[nodiscard]] constexpr bool authorizes_verified()const noexcept{return false;}
};
// Measure one already-retained, owner-admitted PCM using the same authenticated
// original definitions and complete 27 binding assembly. Consumers determine
// the authority of the observation; this helper does not grant any authority.
template<class Result,class Consume>
[[nodiscard]] inline std::optional<Result> with_actual_native_population(
    const render::RenderResult& retained,const m10_frozen::P2NativeProductWorkerScope& search_owners,
    const OriginalPreparedReferenceNativeFacts& originals,
    const m11_frozen::NativeFixedPopulation& fixed,ProductNativeOnePassSpec spec,
    const std::string& generation,const std::string& ticket,bool file_based_lra_policy_attested,
    const std::atomic<bool>* cancellation,Consume&& consume) {
    const auto stopped=[&]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    if(stopped()||ticket.empty()||!file_based_lra_policy_attested||
       !original_pair_matches_product_owner(originals,search_owners.current_owner))return {};
    auto definitions=m10_frozen::resolve_original_definitions_from_fixed(
        fixed,originals,search_owners.current_owner,generation,ticket);
    if(!definitions)return {};
    const auto rate=retained.view().format().sample_rate().value();
    if(rate<=0||!bind_product_native_fft_metadata(spec,static_cast<std::uint32_t>(rate))||
       !bind_original_pair_profile_common(spec,originals))return {};
    spec.retain_native_spectral_energy=false;
    auto observation=measure_real_full_owned_pcm_native_once(retained.buffer(),std::move(spec),cancellation);
    if(!observation||!observation.value()->exact_full_resource_m16||stopped())return {};
    const auto& measured=*observation.value();
    const auto candidate_owner=native_product_candidate_identity(search_owners.current_owner,ticket);
    const auto source=m05m06_real::import_actual_full_source(measured.levels,measured.tonal,
        candidate_owner,measured.selected_original_m20_ordinals);
    if(!source.source||!m10_frozen::rebind_independent_original_native_pair(*definitions,originals,candidate_owner))return {};
    const auto bound=m10_frozen::bind_original_native_triple_from_measured_source(
        std::move(*definitions),*source.source,measured.tonal,retained.view(),
        measured.d07_d09,measured.d10_d12,measured.s03_s06,candidate_owner,
        static_cast<std::int64_t>(measured.exact_observed_active_frames),file_based_lra_policy_attested);
    if(!bound.fragments||stopped())return {};
    m07_frozen::ExactTwentySevenFeatureAssembler assembler{generation,true};
    const auto admission=m07_frozen::collect_existing_m05m06_native_fragments(assembler,*bound.fragments);
    if(admission.status!=m07_frozen::NativeFragmentAdmission::accepted_complete)return {};
    const auto population=assembler.complete_canonical_population();
    if(!population)return {};
    if(stopped())return {};
    return consume(measured,candidate_owner,*population);
}
// Independent measurement of the actual retained PROCESSED buffer,
// not another predicted render. Search-era Fixed and definition policy
// remain the comparison authority; owner admission is a separate step.
[[nodiscard]] inline std::optional<ActualProductNumericalEvidence> measure_actual_product(
    const ActualProductReadback& readback,const NativeDraftQualification& accepted,
    const m10_frozen::P2NativeProductWorkerScope& search_owners,
    const OriginalPreparedReferenceNativeFacts& originals,
    const m11_frozen::NativeFixedPopulation& fixed,ProductNativeOnePassSpec spec,
    const std::string& generation,const m08_frozen::AmountConfig& amount,
    const std::array<bool,4>& requested,double ceiling,bool file_based_lra_policy_attested,
    const std::atomic<bool>* cancellation=nullptr) {
    const auto stopped=[&]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    const auto& preview=readback.transaction().typed().graphs().preview();
    const auto job=NativeDraftJob::recreate(preview.rollback_ordinary(),preview.ordinary(),search_owners);
    const auto context=qualification_context(search_owners,fixed,generation,amount,requested,ceiling);
    if(stopped()||!job||!context||!file_based_lra_policy_attested||
       !preview.render_owner_matches(search_owners)||!accepted.context||!accepted.context->matches(*context)||
       accepted.pass!=QualificationPass::candidate||!accepted.admissible_diagnostic()||
       accepted.candidate_identity!=preview.ordinary().candidate_identity||
       !original_pair_matches_product_owner(originals,search_owners.current_owner))return {};
    const auto expected=qualification_ticket(*job,search_owners,generation,fixed.exact_fixed_ticket);
    if(!expected||accepted.ticket!=*expected)return {};
    const auto digest=rgsml::app::internal::native_pcm_sha256(readback.actual()->view()).toStdString();
    if(digest!=preview.fresh_pcm_sha256()||stopped())return {};
    const auto ticket=*expected+"/actual-product/"+std::to_string(readback.publication_epoch())+
        "/"+std::to_string(readback.realization().value)+"/"+digest;
    return with_actual_native_population<ActualProductNumericalEvidence>(*readback.actual(),search_owners,
        originals,fixed,std::move(spec),generation,ticket,file_based_lra_policy_attested,cancellation,
        [&](const auto& measured,const auto& candidate_owner,const auto& population)
            ->std::optional<ActualProductNumericalEvidence> {
        const m13_frozen::M13FreshNativePopulation actual{{},population};
        auto bindings=m13_frozen::compare_m13_accepted_and_fresh_native_bindings(accepted.native_population,actual,true);
        auto proximity=m13_frozen::compare_m13_accepted_and_fresh_native_proximity(
            accepted.native_population,actual,requested,true);
        auto safety=audit_native_observed_safety(fixed,originals,readback.actual()->view(),
            measured.levels,measured.tonal,measured.s03_s06,measured.selected_original_m20_ordinals,
            *measured.exact_full_resource_m16,candidate_owner,population,amount,ceiling);
        if(stopped())return {};
        auto result=ActualProductNumericalEvidence{ticket,digest,std::move(bindings),std::move(proximity.conformance),
            std::move(safety),measured.exact_full_resource_m16->global_linear_peak(),std::move(proximity.verified)};
        // All four domains are measured against the original PREPARED and
        // REFERENCE from the same authenticated population, not the last Fixed.
        // Keep the original requested-domain conformance and safety gates.
        result.global_reporting=m08_frozen::measure_native_gold_proximity(population,{true,true,true,true},true);
        return result;
    });
}
} // namespace rgsml::app::l3_automatch::canonical
