#pragma once
#include "rp_private_review_views.hpp"

namespace rgsml::app::internal {
// Private finite/loop input geometry only; never a device plan.
struct RpPrivateReviewPreflightGeometry final {
    audio::AudioFormat format;
    audio::AudioTimebase timebase;
    core::FrameRange source,crop,local;
    double common_gain;
    bool operator==(const RpPrivateReviewPreflightGeometry&)const=default;
    [[nodiscard]] static std::optional<RpPrivateReviewPreflightGeometry> make(
        const RpPrivateReviewViews& views,std::size_t sampleCap)noexcept
    {
        const auto& a=views.without_intervention;
        const auto& b=views.with_intervention;
        const auto channels=a.format().channel_count();
        const auto n=a.frame_count().value();
        if((channels!=1&&channels!=2)||n<=0||
           static_cast<std::uint64_t>(n)>sampleCap/(2U*channels)||
           a.format()!=b.format()||a.timebase()!=b.timebase()||
           a.format().sample_rate()!=a.timebase().sample_rate()||
           a.timebase().frame_domain_id()!=audio::FrameDomainId::SOURCE_PROCESSING_RATE||
           a.absolute_start_frame().value()!=0||a.absolute_end_frame().value()!=n||
           a.absolute_range()!=b.absolute_range()||a.frame_count()!=b.frame_count()||
           views.source.begin().value()!=0||views.crop.begin().value()<0||
           views.crop.end()>views.source.end()||
           views.crop.end().value()-views.crop.begin().value()!=n||
           !std::isfinite(views.common_gain)||views.common_gain<=0.||views.common_gain>1.)return {};
        switch(a.format().sample_rate().value()){
        case 44100:case 48000:case 88200:case 96000:case 176400:case 192000:break;
        default:return {};
        }
        return RpPrivateReviewPreflightGeometry{a.format(),a.timebase(),views.source,views.crop,
            a.absolute_range(),views.common_gain};
    }
};
}
