#pragma once
#include "rp_private_serial_plan.hpp"
#include "rp_native_pcm_digest.hpp"
#include <rgsml/render/render_result.hpp>
#include <cmath>
#include "../../../dsp/src/internal/impulse_reference_kernel.hpp"

namespace rgsml::app::internal {
// Private explicit IK study, not a detector, default, order or authority.
// The owner copies the admitted study into an immutable request.
// Mode is derived from the explicit IK parameter, not inferred from PCM.
enum class RpPrivateImpulseMode {declick,decrackle};
struct RpPrivateImpulseStudy final {
    std::vector<dsp::internal::ImpulseReferenceRecord> records;
    std::vector<dsp::internal::ImpulseReferenceDomain> domains;
    std::vector<std::uint8_t> selected;
    dsp::internal::ImpulseReferenceParameters parameters;
    [[nodiscard]] RpPrivateImpulseMode mode()const noexcept{
        return parameters.singleton_record?RpPrivateImpulseMode::declick:RpPrivateImpulseMode::decrackle;
    }
};
struct RpPrivateImpulseInput final {
    std::shared_ptr<const RpPrivateSerialPlan> plan;
    RpPrivateSerialPlan::Intent intent;
    std::size_t ordinal;
    std::shared_ptr<const render::RenderResult> predecessor;
    RpNativePcmDigest digest;
    std::weak_ptr<const void> prefix_generation;
    std::shared_ptr<const RpPrivateImpulseStudy> study;
    // AH-C2: only a root tap captured by the serial closure may set this;
    // ordinal 0 is then the evidence-bound first typed stage, never a
    // downstream stage that skipped its predecessor.
    bool root_first_stage{false};
};
[[nodiscard]] inline bool rp_private_impulse_input_valid(
    const RpPrivateImpulseInput& input,std::size_t sampleCap,std::size_t recordCap,
    const std::atomic<bool>* cancel=nullptr)
{
    if((cancel&&cancel->load(std::memory_order_acquire))||!input.plan||!input.study||
       !input.predecessor||(input.ordinal==0U)!=input.root_first_stage||input.prefix_generation.expired()||
       // Downstream predecessors are private runtime-restore candidates;
       // the AH-C2 root predecessor is ordinary PREPARED, bound exactly by
       // the closure root tap and matched-evidence authority instead.
       (!input.root_first_stage&&(!input.predecessor->runtime_restore_candidate()||
           !input.predecessor->signatures().empty())))return false;
    const auto* expected=input.plan->at(input.ordinal);
    if(!expected||!RpPrivateSerialPlan::same_intent(*expected,input.intent))return false;
    const auto view=input.predecessor->view();
    const auto channels=view.format().channel_count();
    const auto frames=view.frame_count().value();
    if((channels!=1&&channels!=2)||frames<=0||
       static_cast<std::uint64_t>(frames)>sampleCap/channels||
       view.absolute_start_frame().value()!=0||
       view.timebase().frame_domain_id()!=audio::FrameDomainId::SOURCE_PROCESSING_RATE)return false;
    const auto& study=*input.study;
    if(study.records.empty()||study.domains.empty()||
       study.records.size()>recordCap||study.domains.size()>recordCap||
       study.selected.size()!=study.records.size()||
       !study.parameters.matrix_element_cap||!study.parameters.sweep_budget)return false;
    bool selected=false;
    for(const auto flag:study.selected){
        if(flag>1U||(cancel&&cancel->load(std::memory_order_acquire)))return false;
        selected=selected||flag!=0U;
    }
    if(!selected)return false;
    const auto& p=study.parameters;
    if(p.order<1||p.min_training_rows<p.order||p.min_flank<p.order||
       p.max_record<1||p.max_component<p.max_record||
       p.order>=frames||p.max_component>frames||!std::isfinite(p.ridge_relative)||
       p.ridge_relative<=0.||!std::isfinite(p.rcond)||p.rcond<=0.||p.rcond>=1.)return false;
    // Cheap allocation-free geometry screening before resource charge.
    const auto ordered=[&](const auto& items){
        for(std::size_t i=0;i<items.size();++i){
            if(cancel&&cancel->load(std::memory_order_acquire))return false;
            const auto& item=items[i];
            if(item.channel>=channels||item.begin<0||item.begin>=item.end||item.end>frames)return false;
            if(i){
                const auto& prev=items[i-1];
                if(item.channel<prev.channel||(item.channel==prev.channel&&item.begin<prev.end))return false;
            }
        }
        return true;
    };
    if(!ordered(study.records)||!ordered(study.domains))return false;
    for(std::size_t i=0;i<study.records.size();++i){
        if(cancel&&cancel->load(std::memory_order_acquire))return false;
        if(study.selected[i]&&study.records[i].end-study.records[i].begin>p.max_record)return false;
    }
    return !(cancel&&cancel->load(std::memory_order_acquire));
}
}
