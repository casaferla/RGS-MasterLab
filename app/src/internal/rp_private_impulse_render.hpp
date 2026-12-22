#pragma once
#include "rp_private_impulse_resources.hpp"
#include "rp_private_stage_pcm.hpp"
#include <array>
#include <bit>
#include <cmath>

namespace rgsml::app::internal {
// Check the existing canonical dependency geometry only while the
// caller holds the charged stage scratch; never invent a component.
[[nodiscard]] inline bool rp_private_impulse_geometry_valid(
    const RpPrivateImpulseInput& input,const RpProductRawSession::StageScratch& scratch,
    const std::atomic<bool>* cancel=nullptr)
{
    if(!input.study||!input.predecessor||(cancel&&cancel->load(std::memory_order_acquire)))return false;
    const auto view=input.predecessor->view();
    const auto frames=view.frame_count().value();
    const auto channels=view.format().channel_count();
    const auto extra=rp_private_impulse_extra_bytes(input);
    if(frames<=0||!extra)return false;
    const auto bytes=RpProductRawSession::stage_scratch_bytes(static_cast<std::size_t>(frames),channels,*extra);
    if(!bytes||!scratch.covers(static_cast<std::size_t>(frames),channels)||scratch.bytes()<*bytes)return false;
    const auto& study=*input.study;
    const auto& p=study.parameters;
    const auto components=dsp::internal::impulse_reference_components(frames,channels,
        study.records,study.domains,study.selected,p.order,p.min_flank,p.max_record,
        p.max_component,p.singleton_record);
    return components&&!components->empty()&&!(cancel&&cancel->load(std::memory_order_acquire));
}
// Non-issuing render helper: no consent, publication or owner callback.
// Only the typed request below can issue an appendable result.
[[nodiscard]] inline std::shared_ptr<const render::RenderResult>
rp_private_impulse_render(const RpPrivateImpulseInput& input,
    const RpProductRawSession::StageScratch& scratch,std::size_t sampleCap,
    std::size_t recordCap,const std::atomic<bool>* cancel=nullptr)
{
    if(!rp_private_impulse_input_valid(input,sampleCap,recordCap,cancel)||
       !rp_private_impulse_geometry_valid(input,scratch,cancel))return {};
    try{
        const auto view=input.predecessor->view();
        const auto channels=view.format().channel_count();
        const auto frames=static_cast<std::size_t>(view.frame_count().value());
        const auto extra=rp_private_impulse_extra_bytes(input);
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
        const auto& study=*input.study;
        auto pcm=dsp::internal::impulse_reference_crop(
            std::span<const std::span<const double>>(planes).first(channels),
            static_cast<double>(view.format().sample_rate().value()),study.records,study.domains,
            study.selected,study.parameters,0,static_cast<std::int64_t>(frames),cancel);
        if(!pcm||pcm->size()!=channels)return {};
        std::array<std::span<const double>,2> output{};
        for(std::size_t ch=0;ch<channels;++ch){
            if((*pcm)[ch].size()!=frames)return {};
            // Independently verify selected-only bitcopy, including
            // untouched channels, nuisance records and signed zero.
            std::size_t j=0;
            for(std::size_t i=0;i<frames;++i){
                if((cancel&&cancel->load(std::memory_order_acquire))||!std::isfinite((*pcm)[ch][i]))return {};
                const auto n=static_cast<std::int64_t>(i);
                while(j<study.records.size()&&(study.records[j].channel<ch||
                    (study.records[j].channel==ch&&study.records[j].end<=n)))++j;
                const bool writable=j<study.records.size()&&study.records[j].channel==ch&&
                    study.records[j].begin<=n&&study.records[j].end>n&&study.selected[j]!=0U;
                if(!writable&&std::bit_cast<std::uint64_t>((*pcm)[ch][i])!=
                    std::bit_cast<std::uint64_t>(planes[ch][i]))return {};
            }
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
