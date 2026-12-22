#pragma once
// Explicit diagnostic-only operating headroom experiment. Never enabled
// by Product. The existing native host still owns every receipt and veto.
#include "l3_canonical_engine_seed_contract.hpp"
#include "l3_canonical_direct_endpoint_scope.hpp"
#include <rgsml/analysis/true_peak_measurement.hpp>
#include <rgsml/render/render_preview.hpp>
#include <cmath>

namespace rgsml::app::l3_automatch::canonical {
struct OperatingHeadroomExperiment final {
    double attenuation_db{};
    std::uint32_t prefix_attempts{},replaced{};
    bool gain_authority{};
    static constexpr std::uint32_t prefix_cap=4U;
    [[nodiscard]] bool valid()const noexcept {
        return (attenuation_db==0.0||attenuation_db==3.0||attenuation_db==4.0||attenuation_db==6.0)&&
            !prefix_attempts&&!replaced;
    }
};
[[nodiscard]] inline std::optional<dsp::ModuleParameterPayload> rebase_headroom_payload(
    const dsp::ModuleParameterPayload& payload,double h) {
    if(const auto* c=std::get_if<dsp::CompressorParameters>(&payload)){
        const auto p=dsp::CompressorParameters::create(c->detector_mode(),c->channel_link(),
            c->threshold_dbfs()-h,c->ratio(),c->knee_db(),c->attack_ms(),c->release_ms(),
            c->rms_time_constant_ms(),c->look_ahead_ms(),c->mix_percent(),c->makeup_gain_db());
        if(!p)return {};
        return dsp::ModuleParameterPayload{*p.value()};
    }
    if(const auto* eq=std::get_if<dsp::DynamicEqParameters>(&payload)){
        std::vector<dsp::DynamicEqBandParameters> bands;
        for(const auto& band:eq->bands()){
            auto spec=band.spec();spec.control.threshold_dbfs-=h;
            const auto shifted=dsp::DynamicEqBandParameters::create(spec);
            if(!shifted)return {};
            bands.push_back(*shifted.value());
        }
        const auto p=dsp::DynamicEqParameters::create(std::move(bands));
        if(!p)return {};
        return dsp::ModuleParameterPayload{*p.value()};
    }
    return payload;
}
[[nodiscard]] inline bool apply_operating_headroom_experiment(
    const EngineSeedRequest& request,MixedOrdinarySeedStream& stream,
    const audio::AudioBufferView source,core::FrameCount block,
    const m09_frozen::NativeOwnerAllocations::AllocateUuid& allocate,
    OperatingHeadroomExperiment& experiment,const std::atomic<bool>* cancellation=nullptr) {
    if(!experiment.valid()||!allocate||!valid_search_budget(request.budget))return false;
    const auto& base=request.baseline;
    const auto& permissions=request.permissions;
    experiment.gain_authority=request.corrective[3]&&permissions.allow_ordinary_additions&&
        permissions.allow_activation[0]&&permissions.allow_payload_change[0];
    if(!experiment.attenuation_db||!experiment.gain_authority)return true;
    const auto nodes=base.chain.instances();
    if(nodes.empty()||!base.inventory.has_p2()||
       slot_for_type(nodes.back().module_type_id())!=Slot::p2||nodes.back().active())return true;
    const auto protected_ids=seed_protected_ids(base,request.project_ids);
    if(!protected_ids)return false;
    const auto gap=nodes.size()-1U;
    const double h=experiment.attenuation_db;
    const auto stopped=[&]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    for(std::size_t i=0;i<stream.entries.size()&&experiment.prefix_attempts<experiment.prefix_cap;++i){
        if(stopped())return false;
        // Preserve V2 predictive witnesses and their exact graph indices.
        if(stream.predictive_tonal&&(stream.predictive_tonal->stream_index==i||
           stream.predictive_tonal->compensated_stream_index==i||
           stream.predictive_tonal->backoff_stream_index==i))continue;
        if(!stream.entries[i].candidate)continue;
        const auto& parent=*stream.entries[i].candidate;
        if(parent.chain.instances().size()<=nodes.size())continue;
        auto additions=reconstruct_ordinary_additions(base.registry,base.chain,base.bindings,
            parent.chain,parent.bindings,*protected_ids);
        if(!additions||additions->empty()||std::any_of(additions->begin(),additions->end(),[&](const auto& a){
            const auto slot=slot_for_type(a.type);
            return a.original_gap!=gap||!slot||*slot==Slot::input_gain||*slot==Slot::p2;
        }))continue;
        bool legal=true;
        for(auto& add:*additions){
            const auto shifted=rebase_headroom_payload(add.parameters,h);
            if(!shifted){legal=false;break;}
            add.parameters=*shifted;
        }
        if(!legal)continue;
        const auto inputId=dsp::ModuleInstanceId::from_uuid(allocate());
        const auto outputId=dsp::ModuleInstanceId::from_uuid(allocate());
        const auto input=dsp::GainParameters::create(-h);
        if(!inputId||!outputId||!input)return false;
        additions->insert(additions->begin(),{gap,*inputId.value(),std::string(slot_types[0]),*input.value()});
        const auto prefix=stage_ordinary_additions(base.registry,base.chain,base.bindings,*additions,*protected_ids);
        if(!prefix)continue;
        const auto renderRequest=render::RenderRequest::create(source,source.absolute_range(),prefix->chain,prefix->bindings,block);
        if(!renderRequest)continue;
        ++experiment.prefix_attempts; // count even failed render or measurement
        const auto rendered=render::render_preview(*renderRequest.value(),*base.registry);
        if(!rendered)continue;
        const auto peak=analysis::measure_true_peak_full_resource(rendered.value()->buffer());
        if(!peak||!peak.value()->global_db_tp()||!std::isfinite(*peak.value()->global_db_tp()))continue;
        const auto recovery=(std::clamp)(request.independent_ceiling-*peak.value()->global_db_tp()-0.1,0.0,h);
        // Full restoration is sonically redundant in this first experiment.
        // Leave that original seed and its coordinate authority unchanged.
        if(h-recovery<=1e-6)continue;
        const auto output=dsp::GainParameters::create(recovery);
        if(!output)return false;
        additions->push_back({gap,*outputId.value(),std::string(slot_types[0]),*output.value()});
        const auto graph=stage_ordinary_additions(base.registry,base.chain,base.bindings,*additions,*protected_ids);
        if(!graph)continue;
        const CandidateDraft variant{graph->registry,graph->chain,graph->bindings,graph->before_identity,graph->after_identity};
        if(!direct_endpoint_candidate_permitted(base,variant,permissions,request.corrective))continue;
        // Fix both operating gains at the measured values. IDIR can refine
        // only the actual DSP additions; full native gates still apply.
        const auto inventory=ordinary_addition_inventory(base,variant,request.sample_rate,
            permissions,request.corrective,request.p2_policy);
        if(!inventory)continue;
        std::vector<CoordinateRequest> coordinates;
        for(const auto& bound:inventory->bindings)
            if(bound.request.instance!=*inputId.value()&&bound.request.instance!=*outputId.value())
                coordinates.push_back(bound.request);
        const auto anchor=search_coordinates(base,variant,coordinates,request.sample_rate,permissions);
        if(!anchor)continue;
        if(std::any_of(stream.entries.begin(),stream.entries.end(),[&](const auto& prior){
            return prior.candidate&&prior.candidate->candidate_identity==variant.candidate_identity;
        }))continue;
        stream.entries[i].candidate=variant;stream.anchors[i]=*anchor;
        ++experiment.replaced;
    }
    return !stopped();
}
} // namespace rgsml::app::l3_automatch::canonical
