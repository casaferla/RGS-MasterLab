#pragma once
#include "l3_canonical_host_receipt_store.hpp"
#include "l3_canonical_native_qualification.hpp"
#include "l3_canonical_gold_decomposition.hpp"
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace rgsml::app::l3_automatch::canonical {

namespace native_gold_detail {
[[nodiscard]] inline bool same_native_snapshot(
    const m08_frozen::NativeProximityPopulationResult& a,
    const m08_frozen::NativeProximityPopulationResult& b) noexcept {
    if(a.canonical_population_current!=b.canonical_population_current)return false;
    for(std::size_t d=0;d<4U;++d) {
        const auto& x=a.domains[d];const auto& y=b.domains[d];
        const auto& u=a.distances[d];const auto& v=b.distances[d];
        if(x.requested!=y.requested||x.effective_coverage!=y.effective_coverage||
           x.proximity.reason!=y.proximity.reason||x.proximity.raw!=y.proximity.raw||
           u.producer_current!=v.producer_current||
           u.required_candidate_components_present!=v.required_candidate_components_present||
           u.prepared_already_within_frozen_close!=v.prepared_already_within_frozen_close||
           u.candidate_within_frozen_close!=v.candidate_within_frozen_close||
           u.baseline_to_gold_distance!=v.baseline_to_gold_distance||
           u.candidate_to_gold_distance!=v.candidate_to_gold_distance)return false;
    }
    return true;
}
} // namespace native_gold_detail

enum class NativeGoldRowStatus : std::uint8_t {
    unsupported,source_missing,zero_support,numeric_invalid,candidate_missing,measured
};
struct NativeGoldRow final {
    std::size_t binding{},component{},domain{};
    std::string binding_id,feature_id,definition_id,selector,population_id;
    double mass{},support{},scale{},deadband{},effective_weight{};
    m08_frozen::Endpoint endpoint{m08_frozen::Endpoint::ordinary};
    std::optional<double> prepared_z,reference_z,candidate_z;
    std::optional<double> native_value;
    std::optional<std::uint64_t> native_valid_count,native_configured_count;
    std::optional<double> prepared_loss,candidate_loss,contribution_pp;
    NativeGoldRowStatus status{NativeGoldRowStatus::unsupported};
};
struct NativeGoldDomain final {
    double configured_mass{},effective_mass{};
    std::vector<std::size_t> measured_rows;
    std::optional<double> ordinary_contribution_pp,policy_override_pp;
    std::optional<double> reconciliation_error,reconciliation_tolerance;
    bool ordinary_reconciled{};
};
struct NativeGoldLedger final {
    std::vector<NativeGoldRow> rows;
    std::array<NativeGoldDomain,4> domains;
    m08_frozen::NativeProximityPopulationResult canonical;
    m08_frozen::ConditionalGlobalReport global;
    [[nodiscard]] constexpr bool authorizes_apply() const noexcept { return false; }
};

[[nodiscard]] inline std::optional<NativeGoldLedger> project_native_gold_ledger(
    const Baseline& baseline,const CandidateDraft& candidate,
    const m10_frozen::P2NativeProductWorkerScope& owners,
    const m11_frozen::NativeFixedPopulation& fixed,const QualificationContext& context,
    const std::array<bool,4>& requested,
    const HostReceiptStore<NativeDraftQualification>& receipts) {
    const auto current_context=qualification_context(owners,fixed,context.generation,
        context.amount,context.requested,context.ceiling);
    if(!current_context||!current_context->matches(context)||context.requested!=requested)return {};
    const auto job=NativeDraftJob::recreate(baseline,candidate,owners);
    if(!job||!job->still_current(owners)||!owners.current_prepared)return {};
    const auto ticket=qualification_ticket(*job,owners,context.generation,fixed.exact_fixed_ticket);
    if(!ticket)return {};
    const auto receipt=receipts.find_unique([&](const auto& evidence){
        return evidence.ticket==*ticket&&evidence.candidate_identity==candidate.candidate_identity&&
            evidence.pass==QualificationPass::candidate&&evidence.context&&
            evidence.context->matches(context)&&evidence.admissible_diagnostic();
    });
    if(!receipt)return {};
    const auto recomputed=m08_frozen::measure_native_gold_proximity(
        receipt->native_population,requested,true);
    if(!recomputed.canonical_population_current||
       !native_gold_detail::same_native_snapshot(recomputed,receipt->proximity))return {};

    NativeGoldLedger out;
    out.canonical=recomputed;
    out.global=m08_frozen::report_requested_domains(recomputed.domains);
    for(std::size_t i=0;i<receipt->native_population.size();++i) {
        const auto& slot=receipt->native_population[i];
        const auto& definition=m07_frozen::kBindings[i];
        const auto domain=static_cast<std::size_t>(definition.domain);
        const auto count=slot.configured.size();
        if(count==0U)return {};
        const volatile double components=static_cast<double>(count);
        const double mass=static_cast<double>(definition.domain_mass.numerator)/
            static_cast<double>(definition.domain_mass.denominator)/components;
        for(std::size_t j=0;j<count;++j) {
            const auto& source=slot.configured[j];
            NativeGoldRow row;
            row.binding=i;row.component=j;row.domain=domain;
            row.binding_id=slot.binding_id;row.feature_id=slot.source_feature_id;
            row.definition_id=slot.exact_feature_dependency;
            row.selector=source.candidate_native.selector;
            row.population_id=source.candidate_native.population_identity;
            row.endpoint=source.candidate_native.endpoint;
            row.native_value=source.candidate_native.value;
            row.native_valid_count=source.candidate_native.valid_count;
            row.native_configured_count=source.candidate_native.configured_count;
            row.mass=mass;row.support=source.paired_native_support;
            row.scale=definition.scale;row.deadband=definition.deadband;
            row.prepared_z=source.prepared.z;row.reference_z=source.reference.z;
            row.candidate_z=source.current_candidate_z;
            auto& target=out.domains[domain];
            target.configured_mass+=mass;
            if(!source.current_valid) {
                row.status=NativeGoldRowStatus::unsupported;
            } else if(!row.prepared_z||!row.reference_z||
                      !std::isfinite(*row.prepared_z)||!std::isfinite(*row.reference_z)) {
                row.status=NativeGoldRowStatus::source_missing;
            } else {
                row.effective_weight=mass*row.support;
                if(!std::isfinite(row.effective_weight)||row.effective_weight<0.0)return {};
                if(row.effective_weight==0.0) {
                    row.status=NativeGoldRowStatus::zero_support;
                } else {
                    target.effective_mass+=row.effective_weight;
                    const double prepared_residual=(*row.prepared_z-*row.reference_z)/row.scale;
                    const double prepared_loss=row.effective_weight*
                        m08_frozen::robust_residual_loss(prepared_residual);
                    if(!std::isfinite(prepared_residual)||!std::isfinite(prepared_loss)) {
                        row.status=NativeGoldRowStatus::numeric_invalid;
                    } else if(!row.candidate_z||!std::isfinite(*row.candidate_z)) {
                        row.prepared_loss=prepared_loss;
                        row.status=NativeGoldRowStatus::candidate_missing;
                    } else {
                        const double candidate_residual=(*row.candidate_z-*row.reference_z)/row.scale;
                        const double candidate_loss=row.effective_weight*
                            m08_frozen::robust_residual_loss(candidate_residual);
                        if(!std::isfinite(candidate_residual)||!std::isfinite(candidate_loss)) {
                            row.status=NativeGoldRowStatus::numeric_invalid;
                        } else {
                            row.prepared_loss=prepared_loss;
                            row.candidate_loss=candidate_loss;
                            row.status=NativeGoldRowStatus::measured;
                            target.measured_rows.push_back(out.rows.size());
                        }
                    }
                }
            }
            out.rows.push_back(std::move(row));
        }
    }
    for(std::size_t d=0;d<4U;++d) {
        if(!requested[d])continue;
        const auto& report=recomputed.domains[d];
        const auto& distance=recomputed.distances[d];
        auto& target=out.domains[d];
        if(!report.effective_coverage||target.configured_mass<=0.0)continue;
        const volatile double configured=target.configured_mass;
        if(target.effective_mass/configured!=*report.effective_coverage)return {};
        if(report.proximity.reason==m08_frozen::ProximityReason::proximity_already_matched) {
            target.policy_override_pp=100.0;
            continue;
        }
        if(report.proximity.reason!=m08_frozen::ProximityReason::comparable)continue;
        if(!report.proximity.raw||!distance.baseline_to_gold_distance||
           !distance.candidate_to_gold_distance)return {};
        std::vector<native_gold_detail::LossPair> losses;
        losses.reserve(target.measured_rows.size());
        for(const auto index:target.measured_rows) {
            const auto& row=out.rows[index];
            if(!row.prepared_loss||!row.candidate_loss)return {};
            losses.push_back({*row.prepared_loss,*row.candidate_loss});
        }
        const double canonical_pp=100.0*(*report.proximity.raw);
        const auto result=native_gold_detail::decompose_ordinary(losses,target.effective_mass,
            *distance.baseline_to_gold_distance,*distance.candidate_to_gold_distance,canonical_pp);
        if(!result||result->contributions_pp.size()!=target.measured_rows.size())return {};
        for(std::size_t i=0;i<target.measured_rows.size();++i)
            out.rows[target.measured_rows[i]].contribution_pp=result->contributions_pp[i];
        target.ordinary_contribution_pp=result->sum_pp;
        target.reconciliation_error=result->reconciliation_error;
        target.reconciliation_tolerance=result->reconciliation_tolerance;
        target.ordinary_reconciled=true;
    }
    return out;
}

} // namespace rgsml::app::l3_automatch::canonical
