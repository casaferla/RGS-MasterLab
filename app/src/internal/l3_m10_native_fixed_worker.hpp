#pragma once
// Execute Fixed independently of each candidate, with the same preserved
// user terminal and the same native binding definitions. Retain native
// measurements, never the Fixed PCM or a proxy score.
#include "l3_m10_p2_bound_native_worker_score.hpp"

namespace rgsml::app::l3_automatch::m10_frozen {
template<class ResolveOriginalNativeTriple>
[[nodiscard]] inline std::optional<m11_frozen::NativeFixedPopulation>
measure_native_fixed_independently(
    const M10P2RealNativeProductJob& fixed_job,
    ProductNativeOnePassSpec spec,
    const std::string& exact_generation,
    const m05m06_real::SourceIdentity& fixed_owner,
    const OriginalPreparedReferenceNativeFacts& originals,
    bool exact_current_fixed_and_endpoint_safety_attested,
    bool file_based_lra_attested,
    ResolveOriginalNativeTriple&& resolve,
    const std::atomic<bool>* cancellation=nullptr)
{
    if(!fixed_job.fixed_only()||
       exact_generation.empty()||!exact_current_fixed_and_endpoint_safety_attested||
       !original_pair_matches_product_owner(originals,fixed_job.owner_stamp())||
       !authentic_product_candidate_identity(fixed_owner,fixed_job.owner_stamp(),
                                             fixed_job.ticket_identity())||
       (cancellation&&cancellation->load(std::memory_order_acquire)))
        return std::nullopt;
    const auto fixed_graph=fixed_job.exact_fixed_graph_content();
    if(!fixed_graph)
        return std::nullopt;
    if(!bind_original_pair_profile_common(spec,originals))return std::nullopt;
    spec.retain_native_spectral_energy=true;
    auto measured=measure_m10_p2_full_native_once(
        fixed_job,std::move(spec),nullptr,cancellation);
    if(!measured||(cancellation&&cancellation->load(std::memory_order_acquire)))
        return std::nullopt;
    const auto active_frames=static_cast<std::int64_t>(
        measured.value()->native.exact_observed_active_frames);
    auto definitions=std::invoke(std::forward<ResolveOriginalNativeTriple>(resolve),
                                  *measured.value());
    if(!definitions)return std::nullopt;
    auto authority=std::make_shared<const P2OriginalRealNativeTriple>(
        retain_original_native_definitions(*definitions));
    auto authority_content=exact_original_native_definition_content(*authority);
    m05m06_real::D03D04NativeSeries native_windows;
    auto bound=bind_p2_original_native_triple_from_independent_full_pair(
        std::move(*definitions),originals,*measured.value(),fixed_owner,
        active_frames,file_based_lra_attested,&native_windows);
    if(!bound.fragments)return std::nullopt;
    m07_frozen::ExactTwentySevenFeatureAssembler assembly{exact_generation,true};
    const auto admission=m07_frozen::collect_existing_m05m06_native_fragments(
        assembly,*bound.fragments);
    if(admission.status!=m07_frozen::NativeFragmentAdmission::accepted_complete)
        return std::nullopt;
    auto population=assembly.complete_canonical_population();
    if(!population)return std::nullopt;
    const auto actual=m05m06_real::import_actual_full_source(
        measured.value()->native.actual.levels,measured.value()->native.actual.tonal,
        fixed_owner,measured.value()->native.selected_original_m20_ordinals);
    if(!actual.source)return std::nullopt;
    const bool stereo_required=originals.prepared.original_m19_m20.channels==2U;
    std::optional<m11_frozen::NativeStereoRawSafety> stereo;
    if(stereo_required)
        stereo=m11_frozen::bind_actual_native_stereo_safety(
            originals.prepared.original_m19_m20,originals.prepared.full_native.s03_s06,
            *actual.source,measured.value()->native.s03_s06,
            exact_current_fixed_and_endpoint_safety_attested,
            exact_current_fixed_and_endpoint_safety_attested);
    std::shared_ptr<const NativeSpectralSeedCarrier> spectral;
    if(measured.value()->native.spectral_seed_carrier)
        spectral=std::make_shared<const NativeSpectralSeedCarrier>(
            std::move(*measured.value()->native.spectral_seed_carrier));
    // Retain only the actual mean spectrum and the native scalar metric
    // inputs. No correlation history, frame PSDs or duplicate FFT pass.
    std::shared_ptr<const analysis::TonalStereoAnalysisResult> tonal_spectrum;
    const auto& source=measured.value()->native.actual.tonal;
    if(source.spectrum_state==analysis::TonalStereoMetricState::AVAILABLE&&
       !source.mean_linear_psd.empty()&&source.selected_spectral_windows>0U){
        analysis::TonalStereoAnalysisResult carrier;
        carrier.scope_begin_frame=source.scope_begin_frame;
        carrier.scope_frame_count=source.scope_frame_count;
        carrier.sample_rate_hz=source.sample_rate_hz;
        carrier.channel_count=source.channel_count;
        carrier.frame_domain=source.frame_domain;
        carrier.complete_spectral_windows=source.complete_spectral_windows;
        carrier.selected_spectral_windows=source.selected_spectral_windows;
        carrier.spectral_all_frames_fallback=source.spectral_all_frames_fallback;
        carrier.spectrum_state=source.spectrum_state;
        carrier.mean_linear_psd=source.mean_linear_psd;
        carrier.primary_bands_1_12=source.primary_bands_1_12;
        tonal_spectrum=std::make_shared<const analysis::TonalStereoAnalysisResult>(std::move(carrier));
    }
    return m11_frozen::NativeFixedPopulation{std::move(*population),true,
        fixed_job.ticket_identity(),fixed_owner.resource_identity,
        fixed_owner.generation,exact_generation,*fixed_graph,
        std::move(authority),std::move(authority_content),
        measured.value()->m16_actual_p2_output.global_linear_peak(),
        stereo_required,std::move(stereo),std::move(native_windows),
        std::move(spectral),std::move(tonal_spectrum)};
}
// Legacy callers with an already constructed candidate keep the
// exact same-Fixed guard; the Product can measure Fixed BEFORE M09.
template<class ResolveOriginalNativeTriple>
[[nodiscard]] inline std::optional<m11_frozen::NativeFixedPopulation>
measure_native_fixed_once(
    const M10P2RealNativeProductJob& fixed_job,
    const M10P2RealNativeProductJob& candidate,
    ProductNativeOnePassSpec spec,const std::string& exact_generation,
    const m05m06_real::SourceIdentity& fixed_owner,
    const OriginalPreparedReferenceNativeFacts& originals,
    bool exact_current_fixed_and_endpoint_safety_attested,bool file_based_lra_attested,
    ResolveOriginalNativeTriple&& resolve,const std::atomic<bool>* cancellation=nullptr)
{
    if(!fixed_job.same_fixed_baseline_as(candidate)||
       fixed_job.ticket_identity()==candidate.ticket_identity()||
       candidate.exact_fixed_graph_content()!=fixed_job.exact_fixed_graph_content())return {};
    return measure_native_fixed_independently(fixed_job,std::move(spec),exact_generation,
        fixed_owner,originals,exact_current_fixed_and_endpoint_safety_attested,
        file_based_lra_attested,std::forward<ResolveOriginalNativeTriple>(resolve),cancellation);
}
// Actual Product Fixed entry: render the immutable MANUAL graph and
// preserved terminal once, prior to creating any artistic candidate.
template<class ResolveOriginalNativeTriple>
[[nodiscard]] inline std::optional<m11_frozen::NativeFixedPopulation>
measure_current_product_fixed(const P2NativeProductWorkerScope& owners,
    const OriginalPreparedReferenceNativeFacts& originals,ProductNativeOnePassSpec spec,
    const std::string& exact_generation,const std::string& fixed_ticket,
    std::uint64_t linked_revision,bool endpoint_safety_attested,bool file_based_lra_attested,
    ResolveOriginalNativeTriple&& resolve,const std::atomic<bool>* cancellation=nullptr)
{
    if(!owners.current_qt_product_epoch_and_m09_m11_attested||
       !owners.current_owner.populated()||!owners.current_prepared||!owners.frozen_registry||
       fixed_ticket.empty()||exact_generation.empty()||!linked_revision||
       !original_pair_matches_product_owner(originals,owners.current_owner)||
       (cancellation&&cancellation->load(std::memory_order_acquire)))return {};
    auto empty=dsp::ProcessingChain::restore(*owners.frozen_registry,
        {dsp::ProcessingStage::MASTER,dsp::ChainSegment::REF_LINKED},linked_revision,{});
    if(!empty)return {};
    auto job=M10P2RealNativeProductJob::create_preserving_user_terminal(
        owners.current_owner,owners.current_prepared,owners.frozen_registry,
        owners.frozen_manual,owners.frozen_manual_bindings,*empty.value(),{},
        fixed_ticket,owners.maximum_block_frames,true);
    if(!job)return {};
    const auto owner=native_product_candidate_identity(owners.current_owner,fixed_ticket);
    return measure_native_fixed_independently(*job.value(),std::move(spec),
        exact_generation,owner,originals,endpoint_safety_attested,file_based_lra_attested,
        std::forward<ResolveOriginalNativeTriple>(resolve),cancellation);
}
} // namespace rgsml::app::l3_automatch::m10_frozen
