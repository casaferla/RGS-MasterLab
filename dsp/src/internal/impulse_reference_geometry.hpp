#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace rgsml::dsp::internal {
// IK1/IK2 geometry only. Ordinal references are private snapshot indices,
// not issued record IDs. No detector, fit, eligibility or PCM writes.
struct ImpulseReferenceRecord final {std::size_t channel;std::int64_t begin,end;};
struct ImpulseReferenceDomain final {std::size_t channel;std::int64_t begin,end;};
struct ImpulseReferenceComponent final {
    std::size_t domain,first_record,end_record; // half-open ordinal interval
    std::int64_t begin,end,left_support,right_support;
};
[[nodiscard]] inline std::optional<std::vector<ImpulseReferenceComponent>>
impulse_reference_components(std::int64_t frames,std::size_t channels,
    std::span<const ImpulseReferenceRecord> records,
    std::span<const ImpulseReferenceDomain> domains,
    std::span<const std::uint8_t> selected,
    std::int64_t p,std::int64_t min_flank,std::int64_t maxlen,
    std::int64_t maxspan,bool singleton_record)
{
    if(frames<=0||(channels!=1&&channels!=2)||p<1||min_flank<p||
       maxlen<1||maxspan<maxlen||selected.size()!=records.size())return {};
    const auto valid=[&](auto list){
        for(std::size_t i=0;i<list.size();++i){
            const auto& r=list[i];
            if(r.channel>=channels||r.begin<0||r.begin>=r.end||r.end>frames)return false;
            if(i){const auto& prior=list[i-1];
                if(r.channel<prior.channel||(r.channel==prior.channel&&r.begin<prior.end))return false;
            }
        }
        return true;
    };
    if(!valid(records)||!valid(domains))return {};
    for(std::size_t i=0;i<records.size();++i)
        if(selected[i]>1U||(selected[i]&&records[i].end-records[i].begin>maxlen))return {};
    try{
        std::vector<std::uint8_t> contained(records.size(),0);
        std::vector<ImpulseReferenceComponent> result;
        for(std::size_t di=0;di<domains.size();++di){
            const auto& domain=domains[di];
            std::size_t first=records.size(),end=records.size();
            for(std::size_t i=0;i<records.size();++i){
                const auto& r=records[i];
                if(r.channel!=domain.channel||r.end<=domain.begin||r.begin>=domain.end)continue;
                if(r.begin<domain.begin||r.end>domain.end||contained[i])return {};
                contained[i]=1;
                if(first==records.size())first=i;
                end=i+1;
            }
            if(first==records.size())continue;
            for(std::size_t a=first;a<end;){
                std::size_t b=a+1;
                // Last sample in prior run = prior.end-1. Thus gap<=p
                // iff next.begin-prior.end < p (no +1 overflow).
                while(b<end&&records[b].begin-records[b-1].end<p)++b;
                bool targeted=false;
                for(std::size_t j=a;j<b;++j)targeted=targeted||selected[j]!=0;
                if(targeted){
                    const auto begin=records[a].begin,finish=records[b-1].end;
                    const auto left=begin-(a==first?domain.begin:records[a-1].end);
                    const auto right=(b==end?domain.end:records[b].begin)-finish;
                    if((singleton_record&&b-a!=1U)||finish-begin>maxspan||
                       left<min_flank||right<min_flank)return {};
                    result.push_back({di,a,b,begin,finish,left,right});
                }
                a=b;
            }
        }
        for(std::size_t i=0;i<records.size();++i)if(selected[i]&&!contained[i])return {};
        return result;
    }catch(...){return {};}
}
}
