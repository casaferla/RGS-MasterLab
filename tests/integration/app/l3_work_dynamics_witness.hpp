#pragma once
#include "internal/l3_canonical_delta_permissions.hpp"
#include "internal/l3_canonical_qt_diagnostic.hpp"
#include <rgsml/dsp/dynamic_eq_parameters.hpp>
#include <rgsml/dsp/transient_shaper_parameters.hpp>
#include <rgsml/dsp/gain_parameters.hpp>
#include <algorithm>
#include <rgsml/core/sha256.hpp>

namespace rgsml::app::l3_automatch::canonical::work_witness {
// Research-only witness from mission 2/3, NOT a general seed. Caller
// must attest input WAV hashes, effective Amount, and independent ceiling.
[[nodiscard]] inline std::optional<CandidateDraft> dynamics(
    const Baseline& baseline,const SeedPermissions& permissions,
    core::Uuid band_id,double gain_db) {
    if(!baseline.inventory.usable()||baseline.inventory.has_p2()||
       baseline.bindings.size()!=6U||
       (gain_db!=0.0&&gain_db!=1.0&&gain_db!=1.5))return {};
    const auto nodes=baseline.chain.instances();
    if(std::any_of(nodes.begin(),nodes.end(),[](const auto& n){return n.active();}))return {};
    const auto old=std::get_if<dsp::DynamicEqParameters>(&baseline.bindings[2].parameters);
    if(!old||std::any_of(old->bands().begin(),old->bands().end(),
        [&](const auto& b){return b.spec().band_id==band_id;}))return {};
    dsp::DynamicEqBandSpec spec;
    spec.band_id=band_id;spec.filter_type=dsp::DynamicEqFilterType::LOW_SHELF;
    spec.routing=dsp::EqRouting::STEREO;spec.shape=dsp::DynamicEqShelfShape{65.0,0.9};
    spec.control={-4.0,15.0,-25.148703210836363,4.0,20.0,4.0,110.0};
    const auto band=dsp::DynamicEqBandParameters::create(spec);
    if(!band||!band.value()->validate_for_audio(44100U,2U))return {};
    const auto deq=dsp::DynamicEqParameters::create({*band.value()});
    const auto ts=dsp::TransientShaperParameters::create(-1.98,1.32);
    if(!deq||!ts)return {};
    std::vector<SlotEdit> edits{
        {Slot::dynamic_eq,baseline.bindings[2].instance_id,*deq.value(),false},
        {Slot::transient,baseline.bindings[3].instance_id,*ts.value(),false}};
    if(gain_db!=0.0) {
        const auto gain=dsp::GainParameters::create(gain_db);
        if(!gain)return {};
        edits.push_back({Slot::input_gain,baseline.bindings[0].instance_id,*gain.value(),false});
    }
    const auto candidate=draft(baseline,edits);
    if(!candidate||!delta_permitted(baseline,*candidate,permissions))return {};
    return candidate;
}

struct DynamicsTrial final {
    double gain_db{};
    std::string graph_sha256;
    NativeDraftQualification measured;
    bool fresh_conforming{};
    std::string fresh_pcm_sha256;
};
struct DynamicsReplay final {
    std::vector<DynamicsTrial> trials;
    std::string fixed_population_digest;
    std::size_t invocations{};
};
// Explicit integration fixture only. Three candidates, fresh on each
// admitted candidate, at most six native render/analyze invocations.
[[nodiscard]] inline std::optional<DynamicsReplay> replay(
    const NativeQtSearchCapture& captured,const NativeQtSearchPolicy& policy,
    const SeedPermissions& permissions,core::Uuid band_id) {
    if(!captured.execution_registry||!captured.current.job.fixed_only()||
       policy.amount.global!=1.0||
       std::any_of(policy.amount.domains.begin(),policy.amount.domains.end(),[](double x){return x!=1.0;})||
       !std::all_of(policy.requested.begin(),policy.requested.end(),[](bool x){return x;})||
       (policy.independent_ceiling_db_tp!=0.0&&policy.independent_ceiling_db_tp!=-1.0)||
       !policy.exact_current_endpoint_safety_attested||!policy.file_based_lra_policy_attested)return {};
    const auto owners=captured.native_worker_scope();
    const auto baseline=capture(owners.frozen_registry,owners.frozen_manual,owners.frozen_manual_bindings);
    if(!baseline)return {};
    const auto view=owners.current_prepared->view();
    if(view.format().sample_rate().value()!=44100||view.format().channel_count()!=2U||
       view.frame_count().value()!=8783999)return {};
    const auto pair=measure_product_qt_original_pair_native_worker(captured.current,
        captured.common_spec.prepared,captured.common_spec.reference,captured.common_spec.common,
        policy.definitions.exact_density_floor,policy.file_based_lra_policy_attested,
        policy.file_based_lra_policy_attested,nullptr);
    if(!pair)return {};
    auto spec=captured.common_spec.prepared;
    spec.candidate_activity=policy.candidate_activity;
    if(!bind_product_native_fft_metadata(spec,44100U)||!bind_original_pair_profile_common(spec,*pair.value()))return {};
    const auto ticket=captured.current.job.ticket_identity();
    const auto fixed=m10_frozen::measure_current_product_fixed(owners,*pair.value(),spec,
        policy.exact_generation,ticket,captured.linked_revision,policy.exact_current_endpoint_safety_attested,
        policy.file_based_lra_policy_attested,[&](const M10P2FullNativeEvidence& measured){
            return m10_frozen::build_current_native_definitions(policy.definitions,*pair.value(),measured,
                owners.current_owner,ticket,spec);
        },nullptr);
    if(!fixed)return {};
    const auto gate=m11_frozen::assess_native_fixed_targets(*fixed,policy.amount,policy.requested);
    if(!gate.valid_current||gate.all_requested_targets_met)return {};
    DynamicsReplay out;
    out.fixed_population_digest=numerical_population_digest(fixed->measured_fixed);
    if(out.fixed_population_digest.size()!=64U)return {};
    for(const double gain:{0.0,1.0,1.5}) {
        const auto candidate=dynamics(*baseline,permissions,band_id,gain);
        if(!candidate)return {};
        const auto job=NativeDraftJob::create(*baseline,*candidate,owners);
        if(!job)return {};
        ++out.invocations;
        auto measured=qualify_native_draft(*job,owners,*pair.value(),*fixed,spec,policy.exact_generation,
            policy.amount,policy.requested,policy.independent_ceiling_db_tp,policy.file_based_lra_policy_attested);
        if(!measured)return {};
        bool conforming=false;
        std::string pcm;
        if(measured->admissible_diagnostic()) {
            ++out.invocations;
            const auto fresh=FreshNativeReplay::execute(*baseline,*candidate,*measured,owners,*pair.value(),*fixed,
                spec,policy.exact_generation,policy.amount,policy.requested,policy.independent_ceiling_db_tp,
                policy.file_based_lra_policy_attested);
            if(!fresh)return {};
            conforming=fresh->conformance().native_numerical_evidence_passed();
            pcm=fresh->evidence().fresh_pcm_sha256;
        }
        out.trials.push_back({gain,core::sha256_hex(std::as_bytes(std::span{candidate->candidate_identity})),
            std::move(*measured),conforming,std::move(pcm)});
    }
    return out;
}
} // namespace rgsml::app::l3_automatch::canonical::work_witness
