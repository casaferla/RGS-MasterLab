#pragma once
#include "impulse_reference_chord.hpp"

namespace rgsml::dsp::internal {
// IH1/2 v0.32: overlapping observations, not executable records.
// Explicit supports, lengths and protection geometry. No detector,
// automatic union, write authority, selection policy or transient inference.
struct ImpulseHypothesisSupport final {std::size_t channel,begin,end;};
struct ImpulseHypothesisCaps final {std::size_t hypotheses,residual_terms;};
struct ImpulseHypothesisCoordinate final {
    std::size_t channel,support,begin,end;
    bool operator==(const ImpulseHypothesisCoordinate&)const=default;
};
struct ImpulseHypothesisRow final {
    ImpulseHypothesisCoordinate coordinate;
    ImpulseChordObservation observation;
};
struct ImpulseHypothesisBank final {
    std::size_t frames,channels,residual_terms;
    std::vector<ImpulseHypothesisRow> rows;
};
[[nodiscard]] inline std::optional<ImpulseHypothesisBank> impulse_ih1_reference(
    std::span<const std::span<const double>> tap,
    std::span<const ImpulseHypothesisSupport> supports,std::span<const std::size_t> lengths,
    ImpulseHypothesisCaps caps,const std::atomic<bool>* cancel=nullptr){
    using impulse_chord_detail::stopped;
    if(stopped(cancel)||(tap.size()!=1&&tap.size()!=2)||tap.front().empty()||
       lengths.empty()||!caps.hypotheses||!caps.residual_terms)return {};
    const auto n=tap.front().size();
    for(const auto plane:tap){
        if(plane.size()!=n)return {};
        for(double v:plane)if(stopped(cancel)||!std::isfinite(v))return {};
    }
    for(std::size_t j=0;j<lengths.size();++j)
        if(stopped(cancel)||!lengths[j]||(j&&lengths[j]<=lengths[j-1]))return {};
    std::size_t total=0,terms=0;
    for(std::size_t j=0;j<supports.size();++j){
        const auto& s=supports[j];
        if(stopped(cancel)||s.channel>=tap.size()||!s.begin||s.begin>=s.end||s.end>=n||
           (j&&(s.channel<supports[j-1].channel||
           (s.channel==supports[j-1].channel&&s.begin<supports[j-1].end))))return {};
        const auto width=s.end-s.begin;
        for(auto len:lengths){
            if(stopped(cancel))return {};
            if(len>width)break;
            if(len>((std::size_t{1}<<20)-1))return {};
            const auto count=width-len+1;
            if(count>caps.hypotheses-total||count>(caps.residual_terms-terms)/len)return {};
            total+=count;terms+=count*len;
        }
    }
    try{
        ImpulseHypothesisBank out{n,tap.size(),terms,{}};
        out.rows.reserve(total);
        // Preflight globally before allocating rows. Evaluate one support
        // at a time; each IO1 call uses the original entire channel.
        for(std::size_t j=0;j<supports.size();++j){
            const auto& s=supports[j];
            std::vector<ImpulseObservationHypothesis> hypotheses;
            for(std::size_t begin=s.begin;begin<s.end;++begin)
                for(auto len:lengths){
                    if(stopped(cancel))return {};
                    if(len>s.end-begin)break;
                    hypotheses.push_back({begin,begin+len});
                }
            const auto observations=impulse_io1_reference(tap[s.channel],hypotheses,
                caps.hypotheses,caps.residual_terms,cancel);
            if(!observations||observations->size()!=hypotheses.size())return {};
            for(std::size_t k=0;k<hypotheses.size();++k){
                if(stopped(cancel))return {};
                out.rows.push_back({{s.channel,j,hypotheses[k].begin,hypotheses[k].end},
                    (*observations)[k]});
            }
        }
        if(stopped(cancel)||out.rows.size()!=total)return {};
        return out;
    }catch(...){return {};}
}
struct ImpulseProtectionFlag final {
    bool write_overlap,endpoint_overlap;
    bool eligible_for_private_projection;
};
// Flags are defined on supplied geometry only. If independent
// justification is absent, do not issue a conservative projection.
// Bank remains unchanged and is not a mask, even when flags are clear.
[[nodiscard]] inline std::optional<std::vector<ImpulseProtectionFlag>>
impulse_ih2_reference(const ImpulseHypothesisBank& bank,
    std::span<const ImpulseHypothesisSupport> protected_intervals,
    bool protection_independently_justified,std::size_t row_cap,
    const std::atomic<bool>* cancel=nullptr){
    using impulse_chord_detail::stopped;
    if(stopped(cancel)||!protection_independently_justified||!row_cap||
       bank.rows.size()>row_cap||!bank.frames||(bank.channels!=1&&bank.channels!=2))return {};
    for(const auto& p:protected_intervals)
        if(stopped(cancel)||p.channel>=bank.channels||p.begin>=p.end||p.end>bank.frames)return {};
    try{
        std::vector<ImpulseProtectionFlag> out;
        out.reserve(bank.rows.size());
        for(const auto& r:bank.rows){
            if(stopped(cancel))return {};
            const auto& h=r.coordinate;
            if(h.channel>=bank.channels||!h.begin||h.begin>=h.end||h.end>=bank.frames||
               r.observation.hypothesis.begin!=h.begin||r.observation.hypothesis.end!=h.end)return {};
            bool w=false,e=false;
            for(const auto& p:protected_intervals){
                if(stopped(cancel))return {};
                if(p.channel!=h.channel)continue;
                w=w||(p.begin<h.end&&h.begin<p.end);
                const auto contains=[&](std::size_t i){return p.begin<=i&&i<p.end;};
                e=e||contains(h.begin-1)||contains(h.end);
            }
            out.push_back({w,e,!w&&!e});
        }
        if(stopped(cancel))return {};
        return out;
    }catch(...){return {};}
}
} // namespace rgsml::dsp::internal
