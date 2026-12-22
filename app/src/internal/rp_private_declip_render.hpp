#pragma once
#include "rp_private_declip_resources.hpp"
#include "rp_private_stage_pcm.hpp"
#include "rp_private_declip_receipt.hpp"
#include <array>

namespace rgsml::app::internal {
struct RpPrivateDeclipRendered final {
    std::shared_ptr<const render::RenderResult> carrier;
    RpNativePcmDigest digest;
    std::vector<double> full_amount;
    dsp::internal::DeclipPostfitResult postfit;
    dsp::internal::DeclipPrivateRoute route;
    dsp::internal::DeclipBurgLocalFailure failure;
};
[[nodiscard]] inline std::optional<RpPrivateDeclipRendered>
rp_private_declip_render(const RpPrivateDeclipInput& input,
    const RpProductRawSession::StageScratch& scratch,std::size_t sampleCap,
    std::size_t recordCap,const std::atomic<bool>* cancel=nullptr)
{
    using namespace dsp::internal;
    if(!rp_private_declip_input_valid(input,sampleCap,recordCap,cancel))return {};
    try{
        const auto view=input.predecessor->view();
        const auto channels=view.format().channel_count();
        const auto frames=static_cast<std::size_t>(view.frame_count().value());
        const auto extra=rp_private_declip_extra_bytes(input);
        if(!extra)return {};
        const auto bytes=RpProductRawSession::stage_scratch_bytes(frames,channels,*extra);
        if(!bytes||!scratch.covers(frames,channels)||scratch.bytes()<*bytes||
           rp_native_view_digest(view,cancel)!=std::optional<RpNativePcmDigest>{input.digest})return {};
        std::array<std::span<const double>,2> planes{};
        for(std::size_t ch=0;ch<channels;++ch){
            const auto plane=view.channel(ch);if(!plane)return {};
            planes[ch]=*plane.value();
        }
        const auto source=std::span<const std::span<const double>>(planes).first(channels);
        const auto& study=*input.study;
        const auto spec=rp_private_declip_spec(study,sampleCap,recordCap);
        const auto fs=static_cast<std::uint64_t>(view.format().sample_rate().value());
        auto result=declip_private_full_region_candidate(source,fs,spec,
            study.burg?&*study.burg:nullptr,cancel,study.fallback?&*study.fallback:nullptr);
        if(!result||result->pcm.size()!=channels)return {};
        std::array<std::span<const double>,2> output{};
        for(std::size_t ch=0;ch<channels;++ch){
            if(result->pcm[ch].size()!=frames)return {};
            output[ch]=result->pcm[ch];
        }
        const auto out=std::span<const std::span<const double>>(output).first(channels);
        const auto digest=rp_native_planar_pcm_sha256_v1(out,cancel);
        if(!digest||*digest==input.digest)return {};
        auto carrier=rp_private_stage_carrier(scratch,*input.predecessor,out,*digest,cancel);
        if(!carrier||carrier==input.predecessor||!carrier->runtime_restore_candidate()||
           !carrier->signatures().empty()||carrier->chain_revision()!=input.predecessor->chain_revision()||
           carrier->view().format()!=view.format()||carrier->view().absolute_range()!=view.absolute_range()||
           rp_native_view_digest(carrier->view(),cancel)!=digest||declip_evidence_detail::stopped(cancel))return {};
        if(!rp_private_declip_receipt_valid(input,*carrier,result->full_amount,result->postfit,
            *digest,sampleCap,recordCap,cancel))return {};
        return RpPrivateDeclipRendered{std::move(carrier),*digest,std::move(result->full_amount),std::move(result->postfit),
            result->route,result->local_failure};
    }catch(...){return {};}
}
}
