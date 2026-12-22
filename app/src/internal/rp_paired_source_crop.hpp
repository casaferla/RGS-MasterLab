#pragma once
#include <rgsml/core/audio_playback_service.hpp>
namespace rgsml::app::internal {
// Shared private paired-crop geometry. Coordinates only, no authority.
class RpPairedSourceCrop final {
public:
    [[nodiscard]] static std::optional<RpPairedSourceCrop> make(
        core::FrameRange crop,core::FrameRange source)noexcept{
        if(source.begin().value()!=0||crop.begin().value()<0||
           crop.end()<=crop.begin()||crop.end()>source.end())return {};
        const auto length=core::FrameCount::create(crop.end().value()-crop.begin().value());
        const auto full=core::FrameCount::create(source.end().value());
        if(!length||!full)return {};
        return RpPairedSourceCrop{crop,*length.value(),*full.value()};
    }
    [[nodiscard]] core::FrameRange crop()const noexcept{return crop_;}
    [[nodiscard]] std::optional<core::FrameIndex> local_seek(core::FrameIndex source)const noexcept{
        if(source<crop_.begin()||source>=crop_.end())return {};
        return core::FrameIndex{source.value()-crop_.begin().value()};
    }
    [[nodiscard]] std::optional<core::PlaybackSnapshot> project(core::PlaybackSnapshot local)const{
        if(!local.duration||*local.duration!=length_||!local.loop||
           local.loop->begin().value()!=0||local.loop->end().value()!=length_.value()||
           local.position.value()<0||local.position.value()>length_.value()||
           local.state==core::PlaybackState::NO_SOURCE||
           local.audibleRealization.phase!=core::AudibleHandoffPhase::UNAVAILABLE||
           local.audibleRealization.realizationId)return {};
        local.position=core::FrameIndex{crop_.begin().value()+local.position.value()};
        local.duration=full_;local.loop=crop_;
        return local;
    }
private:
    RpPairedSourceCrop(core::FrameRange crop,core::FrameCount length,core::FrameCount full)
        :crop_(crop),length_(length),full_(full){}
    core::FrameRange crop_;
    core::FrameCount length_,full_;
};
}
