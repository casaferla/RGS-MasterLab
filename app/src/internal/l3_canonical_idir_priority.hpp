#pragma once
#include "l3_canonical_idir_interactions.hpp"
#include "l3_native_binding_residual_audit.hpp"
#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>
namespace rgsml::app::l3_automatch::canonical {
struct IDIRPriority final {Slot slot;double evidence_weight{};};
// Raw measured weighted losses guide proposals only. The objective and
// protected population are not changed, no invented improvement score.
[[nodiscard]] inline std::optional<std::vector<IDIRPriority>> idir_priorities(
    const BindingResiduals& residuals,const InteractionMask& eligible) {
    std::array<double,7> weights{};
    for(std::size_t i=0;i<residuals.size();++i) {
        const auto& r=residuals[i];
        if(!std::isfinite(r.weighted_loss)||r.weighted_loss<0.0||
           !std::isfinite(r.residual_mass)||r.residual_mass<0.0||
           (r.residual_mass==0.0&&r.weighted_loss!=0.0))return {};
        const auto d=m07_frozen::kBindings[i].domain;
        using D=m07_frozen::Domain;
        if(d==D::tonal)weights[1]+=r.weighted_loss;
        if(d==D::dynamics) {
            if(i>=6U&&i<=11U)weights[4]+=r.weighted_loss;
            if((i>=12U&&i<=14U)||i==9U||i==11U)weights[3]+=r.weighted_loss;
            if(i>=15U&&i<=17U)weights[2]+=r.weighted_loss;
        }
        if(d==D::stereo) {weights[5]+=r.weighted_loss;weights[1]+=r.weighted_loss;}
        if(d==D::loudness) {weights[0]+=r.weighted_loss;weights[6]+=r.weighted_loss;}
    }
    std::vector<IDIRPriority> out;
    for(std::size_t k=0;k<weights.size();++k) {
        if(!std::isfinite(weights[k]))return {};
        if(eligible[k]&&weights[k]>0.0)out.push_back({static_cast<Slot>(k),weights[k]});
    }
    std::stable_sort(out.begin(),out.end(),[](const auto& a,const auto& b){
        return a.evidence_weight>b.evidence_weight;
    });
    return out;
}
} // namespace rgsml::app::l3_automatch::canonical
