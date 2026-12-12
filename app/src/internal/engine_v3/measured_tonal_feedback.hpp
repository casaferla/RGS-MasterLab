#pragma once
#include "fixed_tonal_shape_refit.hpp"
#include "../l3_canonical_native_search_experiment.hpp"
#include "native_binding_ledger.hpp"

namespace rgsml::app::l3_automatch::engine_v3 {

// Host-owned, verified-anchor feedback pilot. Fixed spectrum remains the
// only spectral carrier: estimate local response DIFFERENCES around the
// measured candidate, not an absolute new measured PSD. Neither these
// projections nor their scores can be used as native evidence.
struct MeasuredTonalFeedback final {
    canonical::AnchoredOrdinarySeed seed;
    std::size_t projections{},accepted{},cells{};
    double anchor_proxy{},selected_proxy{},max_standardized_model_error{};
    [[nodiscard]] constexpr bool authorizes_apply()const noexcept{return false;}
};

enum class TonalFeedbackCalibration { measured_offset, model_only };

namespace tonal_feedback_detail {
[[nodiscard]] inline std::optional<MeasuredTonalFeedback> nominate_from_host_evidence(
    const canonical::EngineSeedRequest& request,const m11_frozen::NativeFixedPopulation& fixed,
    const m08_frozen::AmountConfig& amount,const m10_frozen::P2NativeProductWorkerScope& owners,
    const std::string& generation,const canonical::CandidateDraft& graph,
    const canonical::NativeDraftQualification& measured,
    dsp::ModuleInstanceId instance,const std::atomic<bool>* cancellation=nullptr,
    TonalFeedbackCalibration calibration=TonalFeedbackCalibration::measured_offset) {
    namespace c=canonical;
    const auto stopped=[&]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    const std::array<bool,4> tonal{true,false,false,false};
    if(stopped()||request.corrective!=tonal||
       (calibration!=TonalFeedbackCalibration::measured_offset&&calibration!=TonalFeedbackCalibration::model_only)||
       !fixed.measured_fixed_tonal_spectrum||!fixed.original_definition_authority||
       fixed.exact_definition_authority_content.empty()||
       m10_frozen::exact_original_native_definition_content(*fixed.original_definition_authority)!=fixed.exact_definition_authority_content)return {};
    const auto& base=request.baseline;
    const auto context=c::qualification_context(owners,fixed,generation,amount,tonal,request.independent_ceiling);
    if(!context||!measured.context||!measured.context->matches(*context)||
       measured.candidate_identity!=graph.candidate_identity||measured.pass!=c::QualificationPass::candidate||
       !measured.admissible_diagnostic()||!base.matches(owners.frozen_manual,owners.frozen_manual_bindings))return {};
    const auto job=c::NativeDraftJob::recreate(base,graph,owners);
    if(!job)return {};
    const auto ticket=c::qualification_ticket(*job,owners,generation,fixed.exact_fixed_ticket,c::QualificationPass::candidate);
    if(!ticket||*ticket!=measured.ticket)return {};
    for(const auto& n:base.chain.instances())if(n.active()&&n.module_type_id()!=c::slot_types[0])return {};
    const auto found=std::find_if(graph.bindings.begin(),graph.bindings.end(),
        [&](const auto& b){return b.instance_id==instance;});
    if(found==graph.bindings.end())return {};
    const auto* eq=std::get_if<dsp::MultiBandEqParameters>(&found->parameters);
    if(!eq||eq->bands().empty())return {};
    // Restage the exact original generated curve; retained user edits or
    // other additions cannot enter this narrow feedback experiment.
    const auto staged=c::stage_v2_mbeq_seed(request,*eq,instance);
    if(!staged||!staged->entry.candidate||
       staged->entry.candidate->candidate_identity!=graph.candidate_identity)return {};
    const auto ledger=build_native_binding_ledger(fixed,measured.native_population,amount,tonal,tonal);
    if(!ledger||ledger->authoritative_cost.j_target!=measured.target.j_target||
       ledger->authoritative_cost.domain_loss!=measured.target.domain_loss)return {};
    const auto& source=*fixed.measured_fixed_tonal_spectrum;
    const auto& defs=*fixed.original_definition_authority;
    const auto& grid=defs.t01.authoritative_primary_grid;
    const auto common=defs.t02_t06.exact_common;
    const auto floor=defs.t02_t06.exact_accepted_density_floor;
    const auto zero=c::predict_m20_tonal(source,common,floor,grid);
    const auto targets=zero?c::tonal_prediction_targets(fixed,amount,*zero):std::nullopt;
    const auto model=predict_fixed_mbeq_tonal(source,common,floor,grid,*eq);
    if(!targets||!model)return {};
    struct Cell {c::TonalPredictionCell original;double model_z,actual_offset;};
    std::vector<Cell> cells;
    double maxError=0.0;
    for(const auto& cell:*targets){
        if(cell.binding>=measured.native_population.size()||
           cell.component>=measured.native_population[cell.binding].configured.size())return {};
        const auto actual=measured.native_population[cell.binding].configured[cell.component].current_candidate_z;
        const auto fixedZ=fixed.measured_fixed[cell.binding].configured[cell.component].current_candidate_z;
        const auto z=c::predicted_tonal_cell(*model,cell.binding,cell.component);
        if(!actual||!fixedZ||!z||cell.scale<=0.0)return {};
        const double offset=*actual-*fixedZ;
        const double error=std::abs(offset-(*z-cell.baseline))/cell.scale;
        if(!std::isfinite(error))return {};
        maxError=(std::max)(maxError,error);
        cells.push_back({cell,*z,offset});
    }
    const auto score=[&](const c::PredictedM20Tonal& pred)->std::optional<double>{
        double loss=0.0,weight=0.0;
        for(const auto& cell:cells){
            const auto& p=cell.original;
            const auto z=c::predicted_tonal_cell(pred,p.binding,p.component);
            if(!z)return {};
            // Preserve ORIGINAL Fixed guard geometry. Do not recenter
            // the permissible interval on the measured candidate.
            const double projected=calibration==TonalFeedbackCalibration::measured_offset?
                p.baseline+cell.actual_offset+(*z-cell.model_z):*z;
            const auto excess=c::predictive_tonal_guard_excess(p,projected);
            if(!excess||*excess/p.scale>1e-9)return {};
            const double residual=(projected-p.baseline-p.target)/p.scale;
            loss+=p.weight*2.0*(std::hypot(1.0,residual)-1.0);
            weight+=p.weight;
        }
        if(!std::isfinite(loss)||weight<=0.0)return {};
        return loss/weight;
    };
    const auto anchorLoss=score(*model);
    if(!anchorLoss)return {};
    MeasuredTonalFeedback out{*staged,0U,0U,cells.size(),*anchorLoss,*anchorLoss,maxError};
    auto bands=eq->bands();
    for(double step:{0.25,0.1,0.05}){
        for(std::size_t i=0;i<bands.size();++i){
            if(stopped())return {};
            const auto prior=std::get<dsp::BellPayload>(bands[i].payload());
            for(double sign:{-1.0,1.0}){
                auto p=prior;p.gain_db=(std::clamp)(p.gain_db+sign*step,-3.0,3.0);
                if(p.gain_db==0.0||p.gain_db==prior.gain_db)continue;
                const auto band=dsp::EqBandParameters::create(bands[i].band_id(),true,
                    dsp::EqFilterType::BELL,dsp::EqRouting::STEREO,p);
                if(!band)continue;
                auto next=bands;next[i]=*band.value();
                const auto trial=dsp::MultiBandEqParameters::create(next);
                if(!trial)continue;
                ++out.projections;
                const auto prediction=predict_fixed_mbeq_tonal(source,common,floor,grid,*trial.value());
                const auto loss=prediction?score(*prediction):std::nullopt;
                if(!loss||*loss+1e-12>=out.selected_proxy)continue;
                const auto seed=c::stage_v2_mbeq_seed(request,*trial.value(),instance);
                if(!seed)continue;
                out.seed=*seed;out.selected_proxy=*loss;bands=std::move(next);++out.accepted;
            }
        }
    }
    if(stopped())return {};
    return out;
}
} // namespace tonal_feedback_detail

// Preserve the previously qualified, independently replayed control.
[[nodiscard]] inline std::optional<MeasuredTonalFeedback> nominate_measured_tonal_feedback(
    const canonical::EngineSeedRequest& request,const m11_frozen::NativeFixedPopulation& fixed,
    const m08_frozen::AmountConfig& amount,const m10_frozen::P2NativeProductWorkerScope& owners,
    const std::string& generation,const canonical::NativeSearchExperiment& verified,
    dsp::ModuleInstanceId instance,const std::atomic<bool>* cancellation=nullptr) {
    if(!verified.host_verified_proposal_ready()||!verified.selected_candidate||!verified.selected_evidence)return {};
    return tonal_feedback_detail::nominate_from_host_evidence(request,fixed,amount,owners,generation,
        *verified.selected_candidate,*verified.selected_evidence,instance,cancellation);
}

// During a single bounded host invocation, use only a uniquely retained
// admissible receipt. Do not require a separate fresh replay at each step.
[[nodiscard]] inline std::optional<MeasuredTonalFeedback> nominate_receipt_tonal_feedback(
    const canonical::EngineSeedRequest& request,const m11_frozen::NativeFixedPopulation& fixed,
    const m08_frozen::AmountConfig& amount,const m10_frozen::P2NativeProductWorkerScope& owners,
    const std::string& generation,const canonical::CandidateDraft& graph,
    const canonical::HostReceiptStore<canonical::NativeDraftQualification>& receipts,
    const std::string& ticket,dsp::ModuleInstanceId instance,const std::atomic<bool>* cancellation=nullptr,
    TonalFeedbackCalibration calibration=TonalFeedbackCalibration::measured_offset) {
    const std::array<bool,4> tonal{true,false,false,false};
    const auto context=canonical::qualification_context(owners,fixed,generation,amount,tonal,request.independent_ceiling);
    if(!context||ticket.empty()||graph.candidate_identity.empty())return {};
    const auto receipt=receipts.find_unique([&](const auto& observed){
        return observed.ticket==ticket&&observed.candidate_identity==graph.candidate_identity&&
            observed.context&&observed.context->matches(*context)&&
            observed.pass==canonical::QualificationPass::candidate&&observed.admissible_diagnostic();
    });
    if(!receipt)return {};
    return tonal_feedback_detail::nominate_from_host_evidence(request,fixed,amount,owners,generation,
        graph,*receipt,instance,cancellation,calibration);
}
} // namespace rgsml::app::l3_automatch::engine_v3
