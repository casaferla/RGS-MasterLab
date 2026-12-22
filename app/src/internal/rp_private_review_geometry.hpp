#pragma once
#include "rp_private_impulse_input.hpp"
#include "rp_private_noise_input.hpp"
#include <algorithm>
#include <limits>

namespace rgsml::app::internal {
// Explicit native review crop; never inferred from playback selection.
struct RpPrivateReviewSpec final {
    std::size_t begin,end,projection_cap;
    double common_gain;
};
[[nodiscard]] inline bool rp_private_review_geometry_valid(
    audio::AudioBufferView view,const RpPrivateReviewSpec& spec) noexcept
{
    const auto count=view.frame_count().value();
    const auto channels=view.format().channel_count();
    return count>0&&(channels==1||channels==2)&&
        spec.begin<spec.end&&spec.end<=static_cast<std::uint64_t>(count)&&
        std::isfinite(spec.common_gain)&&spec.common_gain>0.&&spec.common_gain<=1.&&
        spec.end-spec.begin<=spec.projection_cap/(2*channels);
}
[[nodiscard]] inline bool rp_private_review_scope_valid(
    const RpPrivateImpulseInput& input,const RpPrivateReviewSpec& spec) noexcept
{
    if(!input.study||!input.predecessor||
       !rp_private_review_geometry_valid(input.predecessor->view(),spec))return false;
    const auto& s=*input.study;
    if(s.selected.size()!=s.records.size())return false;
    bool any=false;
    for(std::size_t i=0;i<s.records.size();++i){
        if(!s.selected[i])continue;
        const auto& r=s.records[i];
        if(r.begin<0||r.end<=r.begin||static_cast<std::uint64_t>(r.begin)<spec.begin||
           static_cast<std::uint64_t>(r.end)>spec.end)return false;
        any=true;
    }
    return any;
}
[[nodiscard]] inline bool rp_private_review_scope_valid(
    const RpPrivateNoiseInput& input,const RpPrivateReviewSpec& spec) noexcept
{
    // Noise reference renders the full native tap. Do not silently
    // represent a local crop as review of all affected samples.
    return input.study&&input.predecessor&&
        rp_private_review_geometry_valid(input.predecessor->view(),spec)&&
        spec.begin==0U&&spec.end==static_cast<std::uint64_t>(input.predecessor->view().frame_count().value());
}
}
