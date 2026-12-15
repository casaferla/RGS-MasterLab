#pragma once
#include "rp_private_serial_plan.hpp"
#include "rp_native_pcm_digest.hpp"
#include <rgsml/render/render_result.hpp>
#include "../../../dsp/src/internal/noise_reference_kernel.hpp"
#include "../../../dsp/src/internal/noise_reference_grid.hpp"
#include <cmath>

namespace rgsml::app::internal {
// Explicit, externally justified reference support on the exact staged
// tap. No noise inference, automatic donor, mode switch or default.
enum class RpPrivateNoiseMode {denoise,dehiss};
struct RpPrivateNoiseStudy final {
    RpPrivateNoiseMode mode;
    std::int64_t window,window_cap,support_begin,support_end;
    std::vector<std::int64_t> starts;
    double minimum_gain;
    std::optional<dsp::internal::NoiseReferenceBand> band;
    std::uint64_t work_cap;
};
struct RpPrivateNoiseInput final {
    std::shared_ptr<const RpPrivateSerialPlan> plan;
    RpPrivateSerialPlan::Intent intent;
    std::size_t ordinal;
    std::shared_ptr<const render::RenderResult> predecessor;
    RpNativePcmDigest digest;
    std::weak_ptr<const void> prefix_generation;
    std::shared_ptr<const RpPrivateNoiseStudy> study;
};
[[nodiscard]] inline bool rp_private_noise_input_valid(
    const RpPrivateNoiseInput& input,std::size_t sampleCap,std::size_t recordCap,
    const std::atomic<bool>* cancel=nullptr)
{
    if((cancel&&cancel->load(std::memory_order_acquire))||!input.plan||!input.study||
       !input.predecessor||!input.ordinal||input.prefix_generation.expired()||
       !input.predecessor->runtime_restore_candidate()||!input.predecessor->signatures().empty())return false;
    const auto* expected=input.plan->at(input.ordinal);
    if(!expected||!RpPrivateSerialPlan::same_intent(*expected,input.intent))return false;
    const auto view=input.predecessor->view();
    const auto channels=view.format().channel_count();
    const auto frames=view.frame_count().value();
    if((channels!=1&&channels!=2)||frames<=0||
       static_cast<std::uint64_t>(frames)>sampleCap/channels||
       view.absolute_start_frame().value()!=0||
       view.timebase().frame_domain_id()!=audio::FrameDomainId::SOURCE_PROCESSING_RATE)return false;
    const auto& study=*input.study;
    if(study.starts.empty()||study.starts.size()>recordCap||
       study.window<4||study.window>study.window_cap||
       !std::isfinite(study.minimum_gain)||study.minimum_gain<0.||study.minimum_gain>=1.)return false;
    const auto grid=dsp::internal::NoiseReferenceGrid::create(frames,study.window);
    if(!grid||!grid->profile_support_valid(study.support_begin,study.support_end,study.starts))return false;
    // Direct DFT reference only: bound both profile and full tap
    // transform work, including inverse, without overflow.
    if(!study.work_cap)return false;
    const auto w=static_cast<std::uint64_t>(study.window);
    const auto jobs=static_cast<std::uint64_t>(grid->last_index())+4U;
    const auto refs=static_cast<std::uint64_t>(study.starts.size());
    if(refs>(std::numeric_limits<std::uint64_t>::max)()-jobs)return false;
    auto budget=study.work_cap;
    for(const auto factor:{w,w,static_cast<std::uint64_t>(channels),std::uint64_t{2}}){
        if(!factor||budget<factor)return false;
        budget/=factor;
    }
    if(jobs+refs>budget)return false;
    const auto fs=static_cast<double>(view.format().sample_rate().value());
    if(fs!=44100.&&fs!=48000.&&fs!=88200.&&fs!=96000.&&fs!=176400.&&fs!=192000.)return false;
    switch(study.mode){
    case RpPrivateNoiseMode::denoise:
        if(study.band)return false;
        break;
    case RpPrivateNoiseMode::dehiss:
        if(!study.band||!std::isfinite(study.band->first)||!std::isfinite(study.band->second)||
           study.band->first<0.||study.band->first>=study.band->second||study.band->second>fs/2.)return false;
        break;
    default:return false;
    }
    return !(cancel&&cancel->load(std::memory_order_acquire));
}
}
