#pragma once
#include "impulse_reference_alternatives.hpp"

namespace rgsml::dsp::internal {
// IM2 v0.33: D'=D union H, selected S=H in a hypothetical world.
// No inference that H is defective or authorized; no new renderer.
struct ImpulseHypotheticalRecords final {
    std::vector<ImpulseReferenceRecord> records;
    std::vector<std::uint8_t> selected;
};
[[nodiscard]] inline std::optional<ImpulseHypotheticalRecords> impulse_im2_records(
    const ImpulseAlternativePlan& plan,std::size_t alternative,
    const std::atomic<bool>* cancel=nullptr){
    using namespace impulse_alternative_detail;
    if(stopped(cancel)||alternative>=plan.alternatives.size()||
       plan.coordinates.size()!=plan.reasons.size()||!plan.frames||
       plan.frames>static_cast<std::uint64_t>((std::numeric_limits<std::int64_t>::max)()))return {};
    try{
        const auto& h=plan.alternatives[alternative];
        if(h.empty()||h.size()>(std::numeric_limits<std::size_t>::max)()-plan.known.size())return {};
        ImpulseHypotheticalRecords out;
        out.records.reserve(plan.known.size()+h.size());out.selected.reserve(plan.known.size()+h.size());
        for(std::size_t j=0;j<h.size();++j){
            if(stopped(cancel)||h[j]>=plan.coordinates.size()||!plan.reasons[h[j]].admitted||
               (j&&h[j]<=h[j-1]))return {};
            const auto& c=plan.coordinates[h[j]];
            if(c.channel>=plan.channels||!c.begin||c.begin>=c.end||c.end>=plan.frames||
               (j&&!compatible(plan.coordinates[h[j-1]],c)))return {};
        }
        const auto key=[](const ImpulseReferenceRecord& r){return std::tuple{r.channel,r.begin,r.end};};
        const auto valid=[&](const ImpulseReferenceRecord& r){
            return r.channel<plan.channels&&r.begin>=0&&r.begin<r.end&&
                static_cast<std::uint64_t>(r.end)<=plan.frames;
        };
        std::size_t a=0,b=0;
        while(a<plan.known.size()||b<h.size()){
            if(stopped(cancel))return {};
            ImpulseReferenceRecord next{};
            bool take=false;
            if(b<h.size()){
                const auto& c=plan.coordinates[h[b]];
                next={c.channel,static_cast<std::int64_t>(c.begin),static_cast<std::int64_t>(c.end)};
                take=a==plan.known.size()||key(next)<key(plan.known[a]);
            }
            if(take)++b;else next=plan.known[a++];
            if(!valid(next))return {};
            if(!out.records.empty()){
                const auto& prior=out.records.back();
                if(next.channel<prior.channel||(next.channel==prior.channel&&next.begin<prior.end))return {};
            }
            out.records.push_back(next);out.selected.push_back(take?1U:0U);
        }
        if(stopped(cancel))return {};
        return out;
    }catch(...){return {};}
}
enum class ImpulseHypotheticalStatus {kernel_rejected,rendered};
struct ImpulseHypotheticalResult final {
    std::size_t alternative,parameter;
    ImpulseHypotheticalStatus status;
    bool bitwise_identity;
    std::vector<std::vector<double>> pcm;
};
namespace impulse_adapter_detail {
inline bool input_valid(std::span<const std::span<const double>> tap,double fs,
    const ImpulseAlternativePlan& plan,const std::atomic<bool>* cancel)noexcept{
    if(impulse_chord_detail::stopped(cancel)||(fs!=44100.&&fs!=48000.&&fs!=88200.&&
       fs!=96000.&&fs!=176400.&&fs!=192000.)||(plan.channels!=1&&plan.channels!=2)||
       tap.size()!=plan.channels||!plan.frames||
       plan.frames>static_cast<std::uint64_t>((std::numeric_limits<std::int64_t>::max)()))return false;
    for(const auto plane:tap){
        if(plane.size()!=plan.frames)return false;
        for(auto v:plane)if(impulse_chord_detail::stopped(cancel)||!std::isfinite(v))return false;
    }
    return true;
}
}
// No-op is a separate validated reference, never an added hypothesis.
// No candidate rejected by IK is converted to this result.
[[nodiscard]] inline std::optional<std::vector<std::vector<double>>> impulse_im2_noop(
    std::span<const std::span<const double>> tap,double fs,const ImpulseAlternativePlan& plan,
    bool same_tap_justified,const std::atomic<bool>* cancel=nullptr){
    if(!same_tap_justified||!impulse_adapter_detail::input_valid(tap,fs,plan,cancel))return {};
    try{
        std::vector<std::vector<double>> pcm;
        for(auto plane:tap)pcm.emplace_back(plane.begin(),plane.end());
        if(impulse_chord_detail::stopped(cancel))return {};
        return pcm;
    }catch(...){return {};}
}
[[nodiscard]] inline std::optional<ImpulseHypotheticalResult> impulse_im2_reference(
    std::span<const std::span<const double>> tap,double fs,const ImpulseAlternativePlan& plan,
    std::size_t alternative,std::size_t parameter,bool same_tap_justified,
    const std::atomic<bool>* cancel=nullptr){
    using impulse_chord_detail::stopped;
    if(!same_tap_justified||parameter>=plan.grid.size()||
       !impulse_alternative_detail::valid(plan.grid[parameter],plan.singleton_record)||
       !impulse_adapter_detail::input_valid(tap,fs,plan,cancel))return {};
    const auto records=impulse_im2_records(plan,alternative,cancel);
    if(!records)return {};
    auto pcm=impulse_reference_crop(tap,fs,records->records,plan.domains,records->selected,
        plan.grid[parameter],0,static_cast<std::int64_t>(plan.frames),cancel);
    if(stopped(cancel))return {};
    if(!pcm)return ImpulseHypotheticalResult{alternative,parameter,ImpulseHypotheticalStatus::kernel_rejected,false,{}};
    if(pcm->size()!=tap.size())return {};
    bool identity=true;
    for(std::size_t ch=0;ch<tap.size();++ch){
        if((*pcm)[ch].size()!=plan.frames)return {};
        std::size_t j=0;
        for(std::size_t i=0;i<plan.frames;++i){
            if(stopped(cancel)||!std::isfinite((*pcm)[ch][i]))return {};
            while(j<records->records.size()&&(records->records[j].channel<ch||
                (records->records[j].channel==ch&&static_cast<std::uint64_t>(records->records[j].end)<=i)))++j;
            const bool selected=j<records->records.size()&&records->records[j].channel==ch&&
                static_cast<std::uint64_t>(records->records[j].begin)<=i&&records->selected[j]!=0;
            const bool equal=std::bit_cast<std::uint64_t>((*pcm)[ch][i])==std::bit_cast<std::uint64_t>(tap[ch][i]);
            if(!selected&&!equal)return {};
            identity=identity&&equal;
        }
    }
    if(stopped(cancel))return {};
    return ImpulseHypotheticalResult{alternative,parameter,ImpulseHypotheticalStatus::rendered,identity,std::move(*pcm)};
}
} // namespace rgsml::dsp::internal
