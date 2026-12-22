#pragma once
// Retain the actual independent P04 context, not a manually asserted
// event-availability flag. Source and Fixed memberships are distinct.
#include "l3_m05m06_original_prepared_reference_pair.hpp"
#include "l3_m11_native_fixed_population.hpp"
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string_view>

namespace rgsml::app::l3_automatch {
struct NativeEventSourceAudit final {
    std::uint64_t events{},valid{};
    std::optional<double> support;
    bool descriptor_grade{};
};
struct NativeEventContextAudit final {
    std::array<std::array<NativeEventSourceAudit,3>,3> descriptor_sources{}; // descriptor, P/G/F
    bool observed{},exact_comparable{};
};
[[nodiscard]] inline NativeEventContextAudit inspect_native_event_context(
    const OriginalPreparedReferenceNativeFacts& originals,
    const m11_frozen::NativeFixedPopulation& fixed,
    const OfflineProductOwnerStamp& stamp,const std::string& generation)
{
    NativeEventContextAudit out;
    if(!original_pair_matches_product_owner(originals,stamp)||
       !fixed.exact_independent_fixed_and_endpoint_safety_attested||
       fixed.exact_m07_generation!=generation||generation.empty()||
       fixed.exact_definition_authority_content.empty()||
       fixed.measured_fixed.size()!=m07_frozen::kBindings.size()||
       !authentic_product_candidate_identity(
           {fixed.exact_fixed_resource_identity,fixed.exact_fixed_source_generation,true},
           stamp,fixed.exact_fixed_ticket))return out;
    const auto& p=originals.prepared.full_native.d07_d09;
    const auto& g=originals.reference.full_native.d07_d09;
    using R=m05m06_real::P04ProductObservationReason;
    if(p.reason!=R::ready||g.reason!=R::ready)return out;
    out.observed=true;
    out.exact_comparable=true;
    for(std::size_t d=0;d<3U;++d) {
        const auto convert=[](const m05m06_real::NativeTransientDescriptor& x) {
            return NativeEventSourceAudit{x.canonical_events,x.valid_descriptor_events,
                x.native_support,x.reference_grade()&&!x.exact_event_population_identity.empty()};
        };
        auto& row=out.descriptor_sources[d];
        row[0]=convert(p.original_d07_d08_d09_type7.d07_d08_d09[d]);
        row[1]=convert(g.original_d07_d08_d09_type7.d07_d08_d09[d]);
        const auto& slot=fixed.measured_fixed[12U+d];
        if(slot.binding_id!=m07_frozen::kBindings[12U+d].binding_id||
           !slot.feature_authority_attested||slot.exact_feature_dependency.empty()||
           slot.configured.size()!=3U) {out.exact_comparable=false;continue;}
        const auto& first=slot.configured.front().candidate_native;
        if(first.valid_count&&first.configured_count&&*first.valid_count<=*first.configured_count) {
            row[2].events=*first.configured_count;row[2].valid=*first.valid_count;
            if(row[2].events>0U)
                row[2].support=static_cast<double>(row[2].valid)/static_cast<double>(row[2].events);
        }
        bool complete=row[2].valid>=8U&&row[2].events>=8U&&!first.population_identity.empty();
        constexpr std::array<std::string_view,3> selectors{"P10","P50","P90"};
        for(std::size_t k=0;k<3U;++k) {
            const auto& c=slot.configured[k];const auto& n=c.candidate_native;
            complete=complete&&c.current_valid&&c.paired_native_support>0.0&&
                c.prepared.z&&c.reference.z&&c.current_candidate_z&&n.value&&
                std::isfinite(*c.current_candidate_z)&&std::isfinite(*n.value)&&
                n.selector==selectors[k]&&n.population_identity==first.population_identity&&
                n.valid_count==first.valid_count&&n.configured_count==first.configured_count;
        }
        row[2].descriptor_grade=complete;
        out.exact_comparable=out.exact_comparable&&row[0].descriptor_grade&&
            row[1].descriptor_grade&&row[2].descriptor_grade;
    }
    return out;
}
} // namespace rgsml::app::l3_automatch
