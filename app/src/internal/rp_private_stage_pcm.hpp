#pragma once
#include "rp_product_raw_session.hpp"
#include "rp_native_pcm_digest.hpp"
#include <rgsml/audio/audio_buffer.hpp>
#include <cmath>
#include <limits>

namespace rgsml::app::internal {
// Common leased immutable full-native payload constructor. No owner
// publication, render recipe, policy, canonical stage ID or consent.
[[nodiscard]] inline std::shared_ptr<const audio::AudioBuffer> rp_private_stage_pcm(
    const RpProductRawSession::StageScratch& scratch,audio::AudioBufferView predecessor,
    std::span<const std::span<const double>> planes,const RpNativePcmDigest& expected,
    const std::atomic<bool>* cancel=nullptr)
{
    const auto stopped=[cancel]{return cancel&&cancel->load(std::memory_order_acquire);};
    const auto channels=predecessor.format().channel_count();
    const auto count=predecessor.frame_count();
    if(stopped()||count.value()<=0||
       static_cast<std::uint64_t>(count.value())>(std::numeric_limits<std::size_t>::max)()||
       predecessor.absolute_start_frame().value()!=0||
       predecessor.timebase().frame_domain_id()!=audio::FrameDomainId::SOURCE_PROCESSING_RATE||
       !scratch.covers(static_cast<std::size_t>(count.value()),channels)||
       planes.size()!=channels)return {};
    try{
        for(const auto plane:planes)
            if(plane.size()!=static_cast<std::size_t>(count.value()))return {};
        const auto digest=rp_native_planar_pcm_sha256_v1(planes,cancel);
        if(!digest||*digest!=expected||stopped())return {};
        auto buffer=audio::AudioBuffer::create(predecessor.format(),
            audio::FrameDomainId::SOURCE_PROCESSING_RATE,core::FrameIndex{0},count);
        if(!buffer)return {};
        for(std::size_t ch=0;ch<channels;++ch){
            auto dest=buffer.value()->mutable_view().channel(ch);
            if(!dest||dest.value()->size()!=planes[ch].size())return {};
            for(std::size_t i=0;i<planes[ch].size();++i){
                if((i%4096U)==0U&&stopped())return {};
                if(!std::isfinite(planes[ch][i]))return {};
                (*dest.value())[i]=planes[ch][i];
            }
        }
        const auto copied=rp_native_view_digest(buffer.value()->view(),cancel);
        if(stopped()||!copied||*copied!=expected)return {};
        return attach_rp_pcm_lease(std::move(*buffer.value()),scratch.lease());
    }catch(...){return {};}
}
}
