#pragma once
#include "rp_private_review_geometry.hpp"
#include "../../../dsp/src/internal/dehum_reference_audition.hpp"
#include <bit>

namespace rgsml::app::internal {
// Verify exact immutable pair and actual changed scope without rerender.
template<class Result,class Stop>
[[nodiscard]] inline bool rp_private_review_verify(const Result& result,
    const RpPrivateReviewSpec& spec,std::size_t sampleCap,Stop stopped,
    const std::atomic<bool>* cancel=nullptr)
{
    const auto& input=result.input();
    const auto candidate=result.candidate();
    if(stopped()||!rp_private_review_scope_valid(input,spec)||!candidate||
       candidate==input.predecessor||!candidate->runtime_restore_candidate()||
       !candidate->signatures().empty()||candidate->chain_revision()!=input.predecessor->chain_revision()||
       result.digest()==input.digest)return false;
    const auto x=input.predecessor->view(),y=candidate->view();
    if(x.format()!=y.format()||x.absolute_range()!=y.absolute_range()||
       x.frame_count().value()<=0)return false;
    const auto channels=x.format().channel_count();
    const auto frames=static_cast<std::size_t>(x.frame_count().value());
    if(frames>sampleCap/channels||
       rp_native_view_digest(x,cancel)!=std::optional<RpNativePcmDigest>{input.digest}||
       rp_native_view_digest(y,cancel)!=std::optional<RpNativePcmDigest>{result.digest()})return false;
    bool changed=false;
    for(std::size_t ch=0;ch<channels;++ch){
        const auto a=x.channel(ch),b=y.channel(ch);
        if(!a||!b||a.value()->size()!=frames||b.value()->size()!=frames)return false;
        for(std::size_t i=0;i<frames;++i){
            if(stopped())return false;
            const auto u=(*a.value())[i],v=(*b.value())[i];
            if(!std::isfinite(u)||!std::isfinite(v))return false;
            const bool inside=i>=spec.begin&&i<spec.end;
            if(std::bit_cast<std::uint64_t>(u)!=std::bit_cast<std::uint64_t>(v)){
                if(!inside)return false;
                changed=changed||u!=v;
            }
            if(inside&&(!dsp::internal::dehum_audition_detail::project_sample(u,spec.common_gain)||
                        !dsp::internal::dehum_audition_detail::project_sample(v,spec.common_gain)))return false;
        }
    }
    return changed&&!stopped();
}
}
