#pragma once
// Bind an independently measured Fixed population to the actual candidate.
// Preserve all configured entries; K contains only the current supported
// Prepared/REFERENCE comparison population. Never derive Fixed from C.
#include "l3_m08_frozen_targeted_population.hpp"
#include "l3_m11_p03_protected_no_regression.hpp"
#include "l3_m11_native_stereo_hard_safety.hpp"
#include "l3_native_seed_measurement_carriers.hpp"
#include <cmath>
#include <optional>
#include <memory>
#include <vector>

namespace rgsml::analysis { struct TonalStereoAnalysisResult; }
namespace rgsml::app::l3_automatch::m10_frozen { struct P2OriginalRealNativeTriple; }
namespace rgsml::app::l3_automatch::m11_frozen {

// Experimental perceptual policy v1, expressed in each binding's actual
// transformed coordinate; do NOT change the frozen target or mask.
// Independent M13 receives the same exact bound allowance.
[[nodiscard]] constexpr double native_protected_perceptual_slack(
    const m07_frozen::Binding& b) noexcept
{
    using D=m07_frozen::Domain;
    using T=m07_frozen::Transform;
    if(b.domain==D::tonal) {
        if(b.transform==T::power_fraction_db)return 0.25;
        if(b.transform==T::log2_positive)return 0.015;
        return 0.10; // native slope coordinate
    }
    if(b.domain==D::dynamics) {
        if(b.transform==T::fisher_z)return 0.01;
        if(b.transform==T::log2_positive)return 0.025;
        return 0.25; // dB/LU spread/contrast
    }
    if(b.domain==D::stereo)
        return b.transform==T::fisher_z?0.01:0.025;
    // TP here is a similarity feature, not the independent M16 ceiling.
    return b.binding_id=="rgsml.reference-match.binding.loudness.l03"?0.10:0.30;
}

// Experimental bounded artistic compromise, above V1's free interval.
// Only nonzero requested amounts; TP similarity has no extra margin.
// Actual M16 and native raw stereo safety remain independent vetoes.
[[nodiscard]] constexpr double native_protected_artistic_margin(
    const m07_frozen::Binding& b) noexcept
{
    using D=m07_frozen::Domain;
    using T=m07_frozen::Transform;
    if(b.domain==D::tonal) {
        if(b.transform==T::power_fraction_db)return 0.50;
        if(b.transform==T::log2_positive)return 0.02;
        return 0.20;
    }
    if(b.domain==D::dynamics) {
        if(b.transform==T::fisher_z)return 0.02;
        if(b.transform==T::log2_positive)return 0.025;
        return 0.25;
    }
    if(b.domain==D::stereo)
        return b.transform==T::fisher_z?0.02:0.05;
    return b.binding_id=="rgsml.reference-match.binding.loudness.l03"?0.0:0.20;
}

struct NativeFixedPopulation final {
    std::vector<m08_frozen::AuthenticatedPairSlot> measured_fixed;
    bool exact_independent_fixed_and_endpoint_safety_attested{};
    // Retained provenance of the independent worker result; the Product
    // scorer must revalidate these before consuming a reusable Fixed.
    std::string exact_fixed_ticket{};
    std::string exact_fixed_resource_identity{};
    std::uint64_t exact_fixed_source_generation{};
    std::string exact_m07_generation{};
    std::vector<std::uint8_t> exact_fixed_graph_content{};
    std::shared_ptr<const m10_frozen::P2OriginalRealNativeTriple> original_definition_authority{};
    std::vector<std::uint8_t> exact_definition_authority_content{};
    std::optional<double> measured_m16_linear_peak{};
    bool stereo_safety_required{};
    std::optional<NativeStereoRawSafety> measured_stereo_safety{};
    std::optional<m05m06_real::D03D04NativeSeries> measured_fixed_native_windows{};
    // Share the once-measured immutable matrix across all M10 cost copies.
    std::shared_ptr<const NativeSpectralSeedCarrier> measured_fixed_spectral_energy{};
    // Research-only bounded M20 mean PSD and primary-band metadata.
    // Shared across Fixed copies; no PCM or per-frame PSD history.
    std::shared_ptr<const analysis::TonalStereoAnalysisResult> measured_fixed_tonal_spectrum{};
};
[[nodiscard]] inline std::optional<std::vector<ProtectedComponent>>
bind_native_fixed_to_candidate(
    const NativeFixedPopulation& fixed,
    const std::vector<m08_frozen::AuthenticatedPairSlot>& candidate,
    const m08_frozen::AmountConfig& amount,std::string* failure_detail=nullptr)
{
    if(failure_detail)failure_detail->clear();
    const auto refuse=[&](std::string reason)->std::optional<std::vector<ProtectedComponent>> {
        if(failure_detail)*failure_detail=std::move(reason);
        return std::nullopt;
    };
    if(!fixed.exact_independent_fixed_and_endpoint_safety_attested||
       candidate.size()!=m07_frozen::kBindings.size()||
       fixed.measured_fixed.size()!=candidate.size())return refuse("Fixed scope/cardinality");
    std::vector<ProtectedComponent> result;
    for(std::size_t i=0;i<candidate.size();++i) {
        const auto& binding=m07_frozen::kBindings[i];
        const auto& c=candidate[i];
        const auto& f=fixed.measured_fixed[i];
        if(c.binding_id!=binding.binding_id||c.binding_id!=f.binding_id||
           c.source_feature_id!=f.source_feature_id||
           c.exact_feature_dependency.empty()||
           c.exact_feature_dependency!=f.exact_feature_dependency||
           !c.feature_authority_attested||!f.feature_authority_attested||
           c.configured.empty()||c.configured.size()!=f.configured.size())
            return refuse("binding authority: "+c.binding_id);
        const auto a=m08_frozen::effective_amount(
            amount,static_cast<std::size_t>(binding.domain));
        if(a.positive_underflow_to_zero||!std::isfinite(a.rounded)||
           a.rounded<0.0||a.rounded>1.0)return refuse("amount: "+c.binding_id);
        for(std::size_t j=0;j<c.configured.size();++j) {
            const auto& x=c.configured[j];
            const auto& y=f.configured[j];
            const auto location=c.binding_id+"["+std::to_string(j)+"]";
            if(x.current_valid!=y.current_valid)return refuse("validity mismatch: "+location);
            if(x.paired_native_support!=y.paired_native_support)return refuse("pair support mismatch: "+location);
            if(x.prepared!=y.prepared||x.reference!=y.reference)return refuse("P/G identity mismatch: "+location);
            if(!std::isfinite(x.paired_native_support)||x.paired_native_support<0.0||
               x.paired_native_support>1.0)return refuse("invalid support: "+location);
            const bool required=x.current_valid&&x.paired_native_support>0.0;
            if(!required) {
                result.push_back({false,false,true});
                continue;
            }
            if(!x.prepared.z||!x.reference.z||!y.current_candidate_z||
               !x.current_candidate_z)return refuse("required coordinate absent: "+location);
            const double p=*x.prepared.z,g=*x.reference.z;
            const double z=*y.current_candidate_z,actual=*x.current_candidate_z;
            const double d=binding.deadband,delta=g-p;
            if(!std::isfinite(p)||!std::isfinite(g)||!std::isfinite(z)||
               !std::isfinite(actual)||!std::isfinite(delta))
                return refuse("nonfinite coordinate: "+location);
            const double distance=std::abs(z-g);
            if(!std::isfinite(distance))return refuse("nonfinite distance: "+location);
            bool protected_component=false;
            if(std::abs(delta)<=d) {
                protected_component=distance<=d;
            } else {
                volatile double directional=delta;
                const double q=(z-p)/directional;
                if(!std::isfinite(q))return refuse("nonfinite progress: "+location);
                // Scalar directional target has no overshoot-distance
                // restriction. Vector partial protection has the frozen
                // per-component distance guard as well.
                protected_component=q>=a.rounded&&
                    (binding.component_share==m07_frozen::ComponentShare::one||
                     distance<=std::abs(delta)+d);
            }
            result.push_back({true,protected_component,true,p,g,z,actual,d,
                native_protected_perceptual_slack(binding),
                a.rounded>0.0?native_protected_artistic_margin(binding):0.0});
        }
    }
    return result;
}
} // namespace rgsml::app::l3_automatch::m11_frozen
