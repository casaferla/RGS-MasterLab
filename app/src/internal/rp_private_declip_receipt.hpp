#pragma once
#include "rp_private_declip_input.hpp"
#include <array>

namespace rgsml::app::internal {
// The reconstructed full original region is retained even when only a
// subset is written. Independently re-evaluate actual leased native PCM,
// not the transient DSP output, before issuing the private worker result.
[[nodiscard]] inline bool rp_private_declip_same_postfit(
    const dsp::internal::DeclipPostfitResult& a,const dsp::internal::DeclipPostfitResult& b) noexcept
{
    const auto sameScore=[](const auto& x,const auto& y){
        return x.lower==y.lower&&x.upper==y.upper&&x.denominator==y.denominator;
    };
    if(!sameScore(a.full,b.full)||!sameScore(a.actual,b.actual)||
       a.components.size()!=b.components.size()||a.global_peak!=b.global_peak||
       a.numerical_changes!=b.numerical_changes||a.bit_changes!=b.bit_changes||
       a.global_peak_pass!=b.global_peak_pass||a.impact_pass!=b.impact_pass)return false;
    for(std::size_t i=0;i<a.components.size();++i){
        const auto& x=a.components[i];const auto& y=b.components[i];
        if(x.scope.start!=y.scope.start||x.scope.end!=y.scope.end||
           !sameScore(x.score,y.score)||x.peak!=y.peak||x.square_sum!=y.square_sum||
           x.peak_pass!=y.peak_pass||x.ms_pass!=y.ms_pass)return false;
    }
    return true;
}
[[nodiscard]] inline bool rp_private_declip_receipt_valid(
    const RpPrivateDeclipInput& input,const render::RenderResult& candidate,
    std::span<const double> fullAmount,const dsp::internal::DeclipPostfitResult& receipt,
    const RpNativePcmDigest& digest,std::size_t sampleCap,std::size_t recordCap,
    const std::atomic<bool>* cancel=nullptr)
{
    using namespace dsp::internal;
    if(!rp_private_declip_input_valid(input,sampleCap,recordCap,cancel)||
       &candidate==input.predecessor.get()||!candidate.runtime_restore_candidate()||
       !candidate.signatures().empty()||candidate.chain_revision()!=input.predecessor->chain_revision()||
       digest==input.digest)return false;
    try{
        const auto x=input.predecessor->view(),y=candidate.view();
        if(x.format()!=y.format()||x.absolute_range()!=y.absolute_range()||
           rp_native_view_digest(x,cancel)!=std::optional<RpNativePcmDigest>{input.digest}||
           rp_native_view_digest(y,cancel)!=std::optional<RpNativePcmDigest>{digest})return false;
        const auto channels=x.format().channel_count();
        std::array<std::span<const double>,2> xp{},yp{};
        for(std::size_t ch=0;ch<channels;++ch){
            const auto xx=x.channel(ch),yy=y.channel(ch);
            if(!xx||!yy)return false;
            xp[ch]=*xx.value();yp[ch]=*yy.value();
        }
        const auto& s=*input.study;
        const auto r=s.records[s.ordinal];
        const std::array<DeclipReferenceInterval,1> scope{{{
            std::max(static_cast<std::size_t>(r.begin),s.scope.start),
            std::min(static_cast<std::size_t>(r.end),s.scope.end)}}};
        const auto actual=declip_cb1_cb2_reference(
            std::span<const std::span<const double>>(xp).first(channels),
            std::span<const std::span<const double>>(yp).first(channels),
            static_cast<std::uint64_t>(x.format().sample_rate().value()),r,fullAmount,
            s.latent,scope,s.impact,s.max_repair_frames,sampleCap*2,1,cancel);
        return actual&&rp_private_declip_same_postfit(*actual,receipt)&&
            declip_cb2_review_reference(*actual,DeclipPostfitRoute::explicit_intent,
                s.review)==DeclipPostfitReview::review_required&&!declip_evidence_detail::stopped(cancel);
    }catch(...){return false;}
}
}
