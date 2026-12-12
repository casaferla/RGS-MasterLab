#pragma once
#include "fixed_mbeq_tonal_projection.hpp"
#include "host_binding_receipt_projection.hpp"

namespace rgsml::app::l3_automatch::engine_v3 {

// Research-only prediction of an additional terminal linear EQ AFTER
// the measured Gain -> Compressor chain. Not an ordinary delta proposal,
// and not valid across P2 or any unknown downstream active DSP.
struct TerminalTonalProjection final {
    canonical::PredictedM20Tonal anchor,projected;
    std::string ticket;
    m10_frozen::ExactCacheBytes candidate_identity;
    [[nodiscard]] constexpr bool authorizes_apply()const noexcept{return false;}
};

[[nodiscard]] inline std::optional<TerminalTonalProjection> predict_terminal_mbeq_from_receipt(
    const canonical::Baseline& baseline,const canonical::CandidateDraft& graph,
    const m10_frozen::P2NativeProductWorkerScope& owners,const m11_frozen::NativeFixedPopulation& fixed,
    const canonical::QualificationContext& context,
    const canonical::HostReceiptStore<canonical::NativeDraftQualification>& receipts,
    const std::string& ticket,const dsp::MultiBandEqParameters& correction) {
    namespace c=canonical;
    if(!fixed.original_definition_authority||fixed.exact_definition_authority_content.empty()||
       m10_frozen::exact_original_native_definition_content(*fixed.original_definition_authority)!=fixed.exact_definition_authority_content||
       !baseline.matches(owners.frozen_manual,owners.frozen_manual_bindings))return {};
    const auto job=c::NativeDraftJob::recreate(baseline,graph,owners);
    if(!job)return {};
    const auto exact=c::qualification_ticket(*job,owners,context.generation,fixed.exact_fixed_ticket);
    const auto current=c::qualification_context(owners,fixed,context.generation,context.amount,context.requested,context.ceiling);
    if(!exact||*exact!=ticket||!current||!current->matches(context))return {};
    bool gain=false,compressor=false;
    for(const auto& node:graph.chain.instances()){
        if(!node.active())continue;
        if(!gain&&!compressor&&node.module_type_id()==c::slot_types[0])gain=true;
        else if(gain&&!compressor&&node.module_type_id()==c::slot_types[4])compressor=true;
        else return {};
    }
    if(!gain||!compressor||baseline.inventory.has_p2())return {};
    const auto ledger=project_host_binding_ledger(receipts,context,fixed,graph.candidate_identity,ticket);
    if(!ledger)return {};
    const auto receipt=receipts.find_unique([&](const auto& observed){
        return observed.ticket==ticket&&observed.candidate_identity==graph.candidate_identity&&
            observed.context&&observed.context->matches(context)&&
            observed.pass==c::QualificationPass::candidate&&observed.admissible_diagnostic();
    });
    if(!receipt||!receipt->measured_tonal_spectrum)return {};
    const auto& spectrum=*receipt->measured_tonal_spectrum;
    if(spectrum.scope_begin_frame!=0||spectrum.scope_frame_count!=owners.current_prepared->view().frame_count().value()||
       spectrum.sample_rate_hz!=owners.current_prepared->view().format().sample_rate().value())return {};
    const auto& defs=*fixed.original_definition_authority;
    const auto& grid=defs.t01.authoritative_primary_grid;
    const auto common=defs.t02_t06.exact_common;
    const auto floor=defs.t02_t06.exact_accepted_density_floor;
    const auto before=c::predict_m20_tonal(spectrum,common,floor,grid);
    const auto after=predict_fixed_mbeq_tonal(spectrum,common,floor,grid,correction);
    if(!before||!after)return {};
    return TerminalTonalProjection{*before,*after,ticket,graph.candidate_identity};
}
} // namespace rgsml::app::l3_automatch::engine_v3
