#pragma once
#include "rp_private_review_view_geometry.hpp"
#include <array>
#include <span>
#include <cmath>

namespace rgsml::app::internal {
// Both views contain native unscaled PCM. Common gain is metadata to be
// applied exactly once by a separately authorized consumer, not here.
// Borrowed views require the live pair pin to remain retained.
struct RpPrivateReviewViews final {
    audio::AudioBufferView without_intervention,with_intervention;
    core::FrameRange source,crop;
    double common_gain;
};
// Validate planes separately; only the narrow owner-issued pin may
// construct a new zero-local AudioBufferView from those borrowed spans.
struct RpPrivateReviewViewPlanes final {
    RpPrivateReviewViewGeometry geometry;
    std::array<std::span<const double>,2> a,b;
    double common_gain;
};
template<class Pair>
[[nodiscard]] inline std::optional<RpPrivateReviewViewPlanes> rp_private_review_view_planes(
    const Pair& pair,const audio::AudioBufferView& source)
{
    if(!pair.structurally_live())return {};
    const auto geometry=RpPrivateReviewViewGeometry::make(source,pair.begin(),pair.end());
    const auto gain=pair.common_gain();
    if(!geometry||!std::isfinite(gain)||gain<=0.||gain>1.)return {};
    const auto channels=source.format().channel_count();
    const auto size=static_cast<std::size_t>(geometry->count.value());
    std::array<std::span<const double>,2> a{},b{};
    for(std::size_t ch=0;ch<channels;++ch){
        const auto x=source.channel(ch);
        const auto aa=pair.channel(false,ch),bb=pair.channel(true,ch);
        if(!x||!aa||!bb||x.value()->size()!=static_cast<std::size_t>(source.frame_count().value())||
           aa->size()!=size||bb->size()!=size||aa->data()!=x.value()->data()+pair.begin())return {};
        a[ch]=*aa;b[ch]=*bb;
    }
    if(!pair.structurally_live())return {};
    return RpPrivateReviewViewPlanes{*geometry,a,b,gain};
}
}
