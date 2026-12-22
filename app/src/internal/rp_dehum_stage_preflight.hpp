#pragma once
#include "rp_dehum_review_decision.hpp"
namespace rgsml::app::internal {
// Private CA3 preflight only. An independently supplied actual candidate
// must be the full native, unscaled correction authenticated by GQ/AP2.
// No rematerialization, new lease, staged publication, or owner transaction.
[[nodiscard]] inline bool dehum_stage_pcm_matches(
    const RpDehumAP2Coordinator::TransportBinding& binding,
    audio::AudioBufferView candidate,const std::atomic<bool>* cancel=nullptr)
{
    const auto& full=binding.review.full;
    if(!full||!binding.review.monitoring||full->source_digest==full->candidate_digest||
       candidate.format()!=binding.source.native_format||
       candidate.absolute_range()!=binding.source.source_range||
       full->affected.begin()<binding.source.source_range.begin()||
       full->affected.end()>binding.source.source_range.end()||
       full->affected.begin()<binding.native_crop.begin()||
       full->affected.end()>binding.native_crop.end())return false;
    const auto actual=rp_native_view_digest(candidate,cancel);
    return actual&&*actual==full->candidate_digest;
}
// Independent stage permission is deliberately separate from CA2 choice.
// Inputs remain borrowed and protected by the supplied existing owner.
// No true result is an issuance, persistent ID or authorization to mutate.
using DehumStageAuthority=std::function<bool(const RpDehumAP2Coordinator::TransportBinding&)>;
[[nodiscard]] inline bool dehum_stage_preflight(RpDehumReviewDecision& decision,
    audio::AudioBufferView candidate,std::shared_ptr<const void> candidateOwner,
    const DehumStageAuthority& stageAuthority,const std::atomic<bool>* cancel=nullptr)
{
    const auto stopped=[cancel]{return cancel&&cancel->load(std::memory_order_acquire);};
    if(stopped()||!candidateOwner||!stageAuthority)return false;
    try{
        const auto before=decision.accepted_binding();
        if(!before||!dehum_stage_pcm_matches(*before,candidate,cancel)||stopped()||
           !stageAuthority(*before)||stopped())return false;
        const auto after=decision.accepted_binding();
        return after&&after->review.full==before->review.full&&
            after->review.revision==before->review.revision&&
            after->review.ordinal==before->review.ordinal&&
            dehum_stage_pcm_matches(*after,candidate,cancel)&&!stopped();
    }catch(...){return false;}
}
}
