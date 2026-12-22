#pragma once
#include <cmath>
#include <cstddef>
#include <optional>
#include <span>
#include <vector>

namespace rgsml::dsp::internal {
// S-A/S-B isolated comparison over a declared complete list of explicit
// plans. These are abstract study inputs, not evidence, eligibility,
// authenticated owner state, or an issued production status/enum.
// A present upper must have been certified independently; this helper
// neither computes nor certifies the bound. No implicit policy or epsilon.
struct DehumReferenceComparison final {
    std::size_t ordinal;
    std::optional<bool> technical,spectral,local;
    std::optional<double> certified_upper;
};
struct DehumReferenceSelection final {
    std::optional<std::size_t> winner_ordinal;
    bool unresolved;
};
[[nodiscard]] inline std::optional<DehumReferenceSelection> select_dehum_reference(
    std::span<const DehumReferenceComparison> completed,std::size_t declared_count,
    bool exact_study_binding,bool complete,bool policy_present,bool cancelled)
{
    if(!exact_study_binding||!complete||!policy_present||cancelled||
       completed.size()!=declared_count)return {};
    try{
        std::vector<unsigned char> seen(declared_count,0);
        DehumReferenceSelection out{{},false};
        double best=0.0; // mathematical no-op comparator, not a threshold
        for(const auto& item:completed){
            if(item.ordinal>=declared_count||seen[item.ordinal]||
               (item.certified_upper&&!std::isfinite(*item.certified_upper)))return {};
            seen[item.ordinal]=1;
            const auto failed=[](std::optional<bool> v){return v.has_value()&&!(*v);};
            if(failed(item.technical)||failed(item.spectral)||failed(item.local))continue;
            if(!item.technical||!item.spectral||!item.local||!item.certified_upper){
                out.unresolved=true;continue;
            }
            const auto upper=*item.certified_upper;
            if(upper<0.0&&(!out.winner_ordinal||upper<best||
               (upper==best&&item.ordinal<*out.winner_ordinal))){
                best=upper;out.winner_ordinal=item.ordinal;
            }
        }
        return out; // winner of certified subset only; unresolved retained
    }catch(...){return {};}
}
}
