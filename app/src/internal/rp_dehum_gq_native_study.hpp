#pragma once
#include "rp_dehum_gq_native_tap.hpp"
#include "rp_dehum_gq_leased_study.hpp"

namespace rgsml::app::internal {
// Private worker-side bridge: retain the exact captured native tap
// and leased result together. No owner calls on workers. The owner
// must recheck currentness and independent profile/plan/policy binding
// before use. This result is neither a correction nor consent.
class RpDehumGQNativeStudy final {
public:
    RpDehumGQNativeStudy(RpDehumGQNativeTap tap,DehumGQLeasedStudy study)
        :tap_(std::move(tap)),study_(std::move(study)){}
    RpDehumGQNativeStudy(const RpDehumGQNativeStudy&)=delete;
    RpDehumGQNativeStudy& operator=(const RpDehumGQNativeStudy&)=delete;
    RpDehumGQNativeStudy(RpDehumGQNativeStudy&&)=default;
    RpDehumGQNativeStudy& operator=(RpDehumGQNativeStudy&&)=delete;
    [[nodiscard]] const DehumGQConditionalStudy* current(
        const RpDehumGQNativeTap::Selector& selector,const SourceSelectionViewModel& source,
        const RpDehumGQNativeTap::Fanout& fanout,std::uint64_t revision)const
    {
        return tap_.current(selector,source,fanout,revision)?&study_.result():nullptr;
    }
private:
    friend class RpDehumAP2Request;
    RpDehumGQNativeTap tap_;
    DehumGQLeasedStudy study_;
};
template<class GateProvider>
[[nodiscard]] inline std::optional<RpDehumGQNativeStudy>
dehum_gq_native_study(
    RpDehumGQNativeTap tap,RpProductRawSession::DehumGQScratch scratch,
    const dsp::internal::DehumReferenceIntegratedSearch& search,
    std::span<const std::span<const double>> hum,double radius,std::size_t sample_cap,
    const DehumGQStudyPremises& premises,GateProvider&& gates,
    offline::OfflineBatchExecutor& executor,const offline::BatchControls& controls,
    std::size_t lanes,bool parallel_safe_gates)
{
    if(controls.cancelled())return {};
    const auto view=tap.native_view();
    const auto channels=view.format().channel_count();
    if(channels<1||channels>2||view.absolute_range()!=tap.stamp().source_range)return {};
    std::array<std::span<const double>,2> planes{};
    for(std::size_t ch=0;ch<channels;++ch){
        const auto channel=view.channel(ch);
        if(!channel)return {};
        planes[ch]=*channel.value();
    }
    const auto input=std::span<const std::span<const double>>(planes).first(channels);
    auto result=dehum_gq_leased_study(std::move(scratch),search,input,hum,
        static_cast<std::uint64_t>(view.format().sample_rate().value()),radius,
        sample_cap,premises,std::forward<GateProvider>(gates),executor,controls,
        lanes,parallel_safe_gates);
    if(!result||controls.cancelled())return {};
    return RpDehumGQNativeStudy{std::move(tap),std::move(*result)};
}
}
