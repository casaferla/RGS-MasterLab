#pragma once
#include "rp_private_noise_resources.hpp"
#include "rp_private_stage_pcm.hpp"
#include <array>

namespace rgsml::app::internal {
// Private explicit single-candidate reference; no causal claims or
// permission to stage/publish. Only typed worker can issue a result.
[[nodiscard]] inline std::shared_ptr<const render::RenderResult>
rp_private_noise_render(const RpPrivateNoiseInput& input,
    const RpProductRawSession::StageScratch& scratch,std::size_t sampleCap,
    std::size_t recordCap,const std::atomic<bool>* cancel=nullptr)
{
    if(!rp_private_noise_input_valid(input,sampleCap,recordCap,cancel))return {};
    try{
        const auto view=input.predecessor->view();
        const auto channels=view.format().channel_count();
        const auto frames=static_cast<std::size_t>(view.frame_count().value());
        const auto extra=rp_private_noise_extra_bytes(input);
        if(!extra)return {};
        const auto bytes=RpProductRawSession::stage_scratch_bytes(frames,channels,*extra);
        if(!bytes||!scratch.covers(frames,channels)||scratch.bytes()<*bytes||
           rp_native_view_digest(view,cancel)!=std::optional<RpNativePcmDigest>{input.digest})return {};
        std::array<std::span<const double>,2> planes{};
        for(std::size_t ch=0;ch<channels;++ch){
            const auto plane=view.channel(ch);
            if(!plane)return {};
            planes[ch]=*plane.value();
        }
        const auto source=std::span<const std::span<const double>>(planes).first(channels);
        const auto& study=*input.study;
        const auto fs=static_cast<double>(view.format().sample_rate().value());
        const auto profile=dsp::internal::noise_reference_profile(source,fs,study.window,
            study.support_begin,study.support_end,study.starts,study.window_cap,cancel);
        if(!profile||profile->size()!=static_cast<std::size_t>(study.window/2)+1U)return {};
        for(const auto power:*profile)
            if(!std::isfinite(power)||power<0.||(cancel&&cancel->load(std::memory_order_acquire)))return {};
        auto pcm=dsp::internal::noise_reference_crop(source,fs,study.window,*profile,
            study.minimum_gain,study.band,0,static_cast<std::int64_t>(frames),study.window_cap,cancel);
        if(!pcm||pcm->size()!=channels)return {};
        std::array<std::span<const double>,2> output{};
        for(std::size_t ch=0;ch<channels;++ch){
            if((*pcm)[ch].size()!=frames)return {};
            output[ch]=(*pcm)[ch];
        }
        const auto out=std::span<const std::span<const double>>(output).first(channels);
        const auto digest=rp_native_planar_pcm_sha256_v1(out,cancel);
        if(!digest||*digest==input.digest)return {};
        auto candidate=rp_private_stage_carrier(scratch,*input.predecessor,out,*digest,cancel);
        if(!candidate||candidate==input.predecessor||!candidate->runtime_restore_candidate()||
           !candidate->signatures().empty()||candidate->chain_revision()!=input.predecessor->chain_revision()||
           candidate->view().format()!=view.format()||candidate->view().absolute_range()!=view.absolute_range()||
           rp_native_view_digest(candidate->view(),cancel)!=digest||
           (cancel&&cancel->load(std::memory_order_acquire)))return {};
        return candidate;
    }catch(...){return {};}
}
}
