#pragma once
#include "gain_residual_step.hpp"
#include "host_binding_receipt_projection.hpp"
#include "coordinated_gain_round.hpp"

namespace rgsml::app::l3_automatch::engine_v3 {

// Read-only host nomination. Do not retain or create a receipt here.
// Restrict the initial scalar hypothesis to an active Gain -> RMS
// Compressor graph with no other active DSP and zero lookahead.
// This is narrower than the general coordinated candidate generator.
[[nodiscard]] inline std::optional<GainResidualStep> nominate_host_gain_residual_step(
    const canonical::Baseline& baseline,const canonical::CandidateDraft& center,
    const canonical::CoordinateInventory& inventory,std::size_t gain_index,std::size_t threshold_index,
    const canonical::HostReceiptStore<canonical::NativeDraftQualification>& receipts,
    const canonical::QualificationContext& context,const m11_frozen::NativeFixedPopulation& fixed,
    const std::string& ticket,const canonical::SeedPermissions& permissions,double trust_radius_db) {
    namespace c=canonical;
    using F=m09_frozen::NativeField;
    if(gain_index>=inventory.bindings.size()||threshold_index>=inventory.bindings.size()||
       inventory.center_identity!=center.candidate_identity||
       !c::exact_coordinate_draft_current(baseline,center))return {};
    const auto assessment=m11_frozen::assess_native_fixed_targets(fixed,context.amount,context.requested);
    if(!assessment.valid_current||!assessment.corrective[1]||!assessment.corrective[3]||
       !c::direct_endpoint_candidate_permitted(baseline,center,permissions,assessment.corrective))return {};
    const auto& g=inventory.bindings[gain_index].request;
    const auto& t=inventory.bindings[threshold_index].request;
    if(g.slot!=c::Slot::input_gain||g.field!=F::gain_db||
       t.slot!=c::Slot::compressor||t.field!=F::threshold_dbfs)return {};
    const auto gp=c::coordinate_instance_position(center,g),tp=c::coordinate_instance_position(center,t);
    if(!gp||!tp||*gp>=*tp||!center.chain.instances()[*gp].active()||
       !center.chain.instances()[*tp].active())return {};
    for(std::size_t i=0;i<center.chain.instances().size();++i)
        if(i!=*gp&&i!=*tp&&center.chain.instances()[i].active())return {};
    const auto* comp=std::get_if<dsp::CompressorParameters>(&center.bindings[*tp].parameters);
    if(!comp||comp->detector_mode()!=dsp::CompressorDetectorMode::RMS||
       comp->channel_link()==dsp::CompressorChannelLink::DUAL_MONO||
       comp->makeup_gain_db()!=0.0||comp->ratio()>2.0||comp->look_ahead_ms()!=0.0)return {};
    const auto ledger=project_host_binding_ledger(receipts,context,fixed,center.candidate_identity,ticket);
    if(!ledger)return {};
    const auto receipt=receipts.find_unique([&](const auto& observed){
        return observed.ticket==ticket&&observed.candidate_identity==center.candidate_identity&&
            observed.context&&observed.context->matches(context)&&
            observed.pass==c::QualificationPass::candidate&&observed.admissible_diagnostic();
    });
    if(!receipt||!receipt->full_m16_peak||receipt->independent_ceiling!=std::optional<double>{context.ceiling})return {};
    for(const auto& row:ledger->ledger.rows){
        if(row.binding_id!="rgsml.reference-match.binding.loudness.l01")continue;
        if(!row.requested||!row.corrective||!row.valid_current||!row.required_in_k||
           row.protected_component||!row.candidate_z||!row.desired_z)return {};
        const auto step=bounded_gain_residual_step(*row.desired_z,*row.candidate_z,
            *receipt->full_m16_peak,context.ceiling,trust_radius_db);
        if(!step)return {};
        const auto allowed=c::direct_endpoint_permissions(permissions,assessment.corrective);
        const auto pair=matched_gain_threshold_drafts(baseline,center,inventory,gain_index,
            threshold_index,step->delta_db,allowed);
        if(!pair||!c::direct_endpoint_candidate_permitted(baseline,pair->gain_only,permissions,assessment.corrective)||
           !c::direct_endpoint_candidate_permitted(baseline,pair->translated,permissions,assessment.corrective))return {};
        return step;
    }
    return {};
}
} // namespace rgsml::app::l3_automatch::engine_v3
