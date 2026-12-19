#pragma once
#include "engine_v3/iso_loudness_projection.hpp"
#include "engine_v3/multi_secant_nomination.hpp"
#include "l3_canonical_engine_final_proposal.hpp"
#include "l3_canonical_engine_search_contract.hpp"
#include "l3_canonical_host_final_assessment.hpp"
#include "l3_canonical_residual_routes.hpp"
#include "l3_native_balanced_residual_attribution.hpp"
#include "l3_canonical_search_experiment.hpp"
#include <algorithm>
#include <cmath>
#include <memory>
#include <functional>
#include <optional>
#include <utility>
#include <vector>

namespace rgsml::app::l3_automatch::canonical {
enum class ExperimentalSearchKind : std::uint8_t { v21, v3, hybrid };

struct ExperimentalCandidate final {
    CandidateDraft draft;
    NativeDraftQualification evidence;
};

[[nodiscard]] inline std::optional<std::size_t> experimental_v21_guided_axis(
    const std::vector<std::size_t>& pending,const CoordinateInventory& inventory,
    const BindingResiduals& residuals,const m10_frozen::TargetCost& fixed,
    const m10_frozen::TargetCost& current) {
    if(pending.empty())return {};
    const auto attribution=balanced_residual_attribution(residuals,fixed,current);
    if(!attribution)return {};
    std::array<std::size_t,7> counts{};
    for(const auto axis:pending) {
        if(axis>=inventory.bindings.size())return {};
        const auto slot=slot_index(inventory.bindings[axis].request.slot);
        if(!slot)return {};
        ++counts[*slot];
    }
    std::array<double,7> weights{};
    for(std::size_t i=0;i<attribution->contributions.size();++i) {
        if(static_cast<std::size_t>(m07_frozen::kBindings[i].domain)>=3U)continue;
        const auto routes=residual_routes(m07_frozen::kBindings[i].binding_id);
        std::size_t available=0U;
        for(std::size_t slot=0;slot<counts.size();++slot)
            if(counts[slot]&&routes[slot])++available;
        if(!available)continue;
        const auto share=attribution->contributions[i]/static_cast<double>(available);
        for(std::size_t slot=0;slot<counts.size();++slot)
            if(counts[slot]&&routes[slot])weights[slot]+=share;
    }
    const auto weight=[&](std::size_t axis) {
        const auto slot=*slot_index(inventory.bindings[axis].request.slot);
        return weights[slot]/static_cast<double>(counts[slot]);
    };
    auto selected=pending.front();
    for(const auto axis:pending) {
        if(!std::isfinite(weight(axis)))return {};
        if(weight(axis)>weight(selected))selected=axis;
    }
    return selected;
}

[[nodiscard]] inline std::optional<std::pair<std::vector<double>,std::vector<int>>>
experimental_probe_geometry(const CoordinateInventory& inventory) {
    const auto n=inventory.bindings.size();
    if(n<2U||n>8U)return {};
    std::vector<double> radii;
    std::vector<int> signs;
    radii.reserve(n);signs.reserve(n);
    for(const auto& binding:inventory.bindings) {
        const auto room_up=1.0-binding.initial_u;
        const auto room_down=binding.initial_u;
        const int sign=binding.reference_u>binding.initial_u?1:
            binding.reference_u<binding.initial_u?-1:
            room_up>=room_down?1:-1;
        const auto room=sign>0?room_up:room_down;
        const auto fraction=(std::min)(0.125,room);
        if(!std::isfinite(fraction)||fraction<=0.0)return {};
        const auto physical=binding.transform.from_normalized(
            binding.initial_u+static_cast<double>(sign)*fraction);
        if(!physical)return {};
        const auto radius=std::abs(*physical-binding.initial_physical);
        if(!std::isfinite(radius)||radius<=0.0)return {};
        radii.push_back(radius);signs.push_back(sign);
    }
    return std::pair{std::move(radii),std::move(signs)};
}

[[nodiscard]] inline bool experimental_receipt_usable(
    const NativeDraftQualification& evidence,const CandidateDraft& draft) {
    return evidence.admissible_diagnostic()&&evidence.pass==QualificationPass::candidate&&
        evidence.candidate_identity==draft.candidate_identity&&!evidence.ticket.empty();
}

template<class Evaluate,class Coordinates>
[[nodiscard]] inline std::optional<SearchExperiment> run_experimental_engine_search(
    ExperimentalSearchKind kind,const EngineSearchRequest& request,
    const Baseline& baseline,const m10_frozen::P2NativeProductWorkerScope& owners,
    const OriginalPreparedReferenceNativeFacts& originals,
    const m11_frozen::NativeFixedPopulation& fixed_population,
    const QualificationContext& context,
    const HostReceiptStore<NativeDraftQualification>& receipts,
    Evaluate&& evaluate,Coordinates&& coordinates,
    const std::atomic<bool>* cancellation=nullptr) {
    (void)originals;
    if(!valid_search_budget(request.budget)||request.budget.complement_attempts||
       request.budget.peak_repair_attempts||request.budget.tonal_gain_attempts||
       request.budget.mbeq_repair_attempts)return {};
    SearchExperiment out;
    const auto stopped=[&]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    const auto screen=screen_canonical_seeds(request.stream,request.fixed,
        request.budget.seed_attempts,[&](const CandidateDraft& draft) {
            ++out.qualification_attempts;
            return std::invoke(evaluate,draft);
        },cancellation);
    if(!screen)return {};
    out.screen=*screen;
    out.cancelled=screen->cancelled;
    if(stopped()||out.cancelled)return out;
    if(!screen->winner||!screen->evidence)return out;
    const auto winner=*screen->winner;
    if(winner>=request.stream.size()||!request.stream[winner].candidate)return {};
    const auto& anchor=*request.stream[winner].candidate;
    const auto& anchor_evidence=*screen->evidence;
    if(!experimental_receipt_usable(anchor_evidence,anchor))return {};
    auto inventory=std::invoke(coordinates,anchor);
    if(!inventory||inventory->center_identity!=anchor.candidate_identity){out.refinement_unavailable=true;return out;}

    std::vector<m10_frozen::ExactCacheBytes> seen;
    seen.reserve(screen->trials.size()+request.budget.refinement.max_attempts);
    for(const auto& trial:screen->trials) {
        if(trial.stream_index>=request.stream.size()||!request.stream[trial.stream_index].candidate)return {};
        seen.push_back(request.stream[trial.stream_index].candidate->candidate_identity);
    }
    std::size_t refinement_issues=0U;
    const auto refinement_limit=(std::min)(
        static_cast<std::size_t>(request.budget.refinement.max_attempts),
        static_cast<std::size_t>(request.budget.total_attempts-request.budget.reserved_fresh_attempts)-
            screen->trials.size());
    out.experimental_budget=std::make_shared<SearchExperiment::ExperimentalBudget>();
    auto& accounting=*out.experimental_budget;
    accounting.refinement_cap=refinement_limit;
    std::size_t route_limit=refinement_limit;
    const auto measure_once=[&](const CandidateDraft& draft)->std::optional<NativeDraftQualification> {
        if(stopped()||draft.candidate_identity.empty())return {};
        const auto prior=std::find(seen.begin(),seen.end(),draft.candidate_identity);
        if(prior!=seen.end()) {
            const auto receipt=receipts.find_unique([&](const auto& observed) {
                return observed.candidate_identity==draft.candidate_identity&&
                    observed.context&&observed.context->matches(context)&&
                    observed.pass==QualificationPass::candidate&&observed.admissible_diagnostic();
            });
            return receipt?std::optional<NativeDraftQualification>{*receipt}:std::nullopt;
        }
        if(refinement_issues>=route_limit)return {};
        seen.push_back(draft.candidate_identity);
        ++refinement_issues;
        return std::invoke(evaluate,draft);
    };

    const auto geometry=experimental_probe_geometry(*inventory);
    if(!geometry){out.refinement_unavailable=true;return out;}
    const auto& radii=geometry->first;
    const auto& signs=geometry->second;
    const auto fixed_cost=m10_frozen::diagnostic_native_target_loss(
        fixed_population,fixed_population.measured_fixed,context.amount,
        request.corrective);
    if(!fixed_cost.valid_measured()){out.refinement_unavailable=true;return out;}

    const auto run_v21=[&]()->std::optional<ExperimentalCandidate> {
        if(!std::all_of(context.requested.begin(),context.requested.end(),[](bool value){return value;}))
            return {};
        std::optional<std::size_t> gain_axis;
        for(std::size_t i=0;i<inventory->bindings.size();++i) {
            const auto& binding=inventory->bindings[i];
            if(binding.request.slot==Slot::input_gain&&
               binding.request.field==m09_frozen::NativeField::gain_db) {
                if(gain_axis)return {};
                gain_axis=i;
            }
        }
        if(!gain_axis||!engine_v3::multi_secant_retained_p2_allowed(
            baseline,anchor,*inventory,request.permissions,false))return {};
        const auto target_lufs=anchor_evidence.integrated_lufs;
        const auto anchor_tds=engine_v3::iso_tds_cost(
            fixed_cost.domain_loss,anchor_evidence.target.domain_loss);
        if(!target_lufs||!std::isfinite(*target_lufs)||!anchor_tds)return {};
        auto best=ExperimentalCandidate{anchor,anchor_evidence};
        auto best_tds=*anchor_tds;
        std::vector<double> incumbent(inventory->bindings.size(),0.0);
        std::optional<double> gain_slope;
        auto calibration=incumbent;
        calibration[*gain_axis]=static_cast<double>(signs[*gain_axis]);
        if(const auto draft=engine_v3::multi_secant_draft(
            baseline,anchor,*inventory,radii,calibration)) {
            const auto measured=measure_once(*draft);
            if(measured&&experimental_receipt_usable(*measured,*draft)&&
               measured->integrated_lufs&&std::isfinite(*measured->integrated_lufs)) {
                const auto slope=(*measured->integrated_lufs-*target_lufs)/calibration[*gain_axis];
                if(std::isfinite(slope)&&std::abs(slope)>=1e-6)gain_slope=slope;
            }
        }
        const auto consider=[&](const std::vector<double>& fractions,std::size_t axis) {
            const auto draft=engine_v3::multi_secant_draft(
                baseline,anchor,*inventory,radii,fractions);
            if(!draft)return;
            const auto measured=measure_once(*draft);
            if(!measured||!experimental_receipt_usable(*measured,*draft)||
               !measured->integrated_lufs||
               !engine_v3::iso_level_within(measured->integrated_lufs,*target_lufs))return;
            const auto tds=engine_v3::iso_tds_cost(fixed_cost.domain_loss,measured->target.domain_loss);
            if(!tds||!(*tds+1e-12<best_tds))return;
            best={*draft,*measured};best_tds=*tds;incumbent=fractions;
            (void)axis;
        };
        for(const double step:{1.0,0.5}) {
            std::vector<std::size_t> pending;
            for(std::size_t axis=0;axis<inventory->bindings.size();++axis)
                if(axis!=*gain_axis)pending.push_back(axis);
            while(!pending.empty()&&!stopped()&&refinement_issues<refinement_limit) {
                const auto chosen=experimental_v21_guided_axis(pending,*inventory,
                    best.evidence.residuals,fixed_cost,best.evidence.target);
                if(!chosen)return {};
                const auto axis=*chosen;
                pending.erase(std::find(pending.begin(),pending.end(),axis));
                auto next=incumbent;
                next[axis]=step*static_cast<double>(signs[axis]);
                if(next==incumbent)continue;
                const auto draft=engine_v3::multi_secant_draft(
                    baseline,anchor,*inventory,radii,next);
                if(!draft)continue;
                const auto measured=measure_once(*draft);
                if(measured&&experimental_receipt_usable(*measured,*draft)&&
                   measured->integrated_lufs) {
                    const auto tds=engine_v3::iso_tds_cost(
                        fixed_cost.domain_loss,measured->target.domain_loss);
                    if(tds&&engine_v3::iso_level_within(measured->integrated_lufs,*target_lufs)&&
                       *tds+1e-12<best_tds) {
                        best={*draft,*measured};best_tds=*tds;incumbent=next;
                    } else if(gain_slope&&refinement_issues<refinement_limit&&
                              !engine_v3::iso_level_within(measured->integrated_lufs,*target_lufs)) {
                        const auto correction=incumbent[*gain_axis]+
                            (*target_lufs-*measured->integrated_lufs)/ *gain_slope;
                        if(std::isfinite(correction)&&std::abs(correction)<=1.0&&
                           !(signs[*gain_axis]<0&&correction>0.0)) {
                            auto corrected=next;corrected[*gain_axis]=correction;
                            consider(corrected,axis);
                        }
                    }
                }
            }
        }
        return best;
    };

    const auto run_v3=[&]()->std::optional<ExperimentalCandidate> {
        if(!std::all_of(context.requested.begin(),context.requested.end(),[](bool value){return value;})||
           !engine_v3::multi_secant_retained_p2_allowed(
               baseline,anchor,*inventory,request.permissions,false))return {};
        // Neutral reference coordinates are regularization anchors, NOT
        // the loudness target. Orient the V3 gain secant with the measured
        // L01 residual; keep the legal trust radius and real native vetoes.
        auto v3_radii=radii;
        auto v3_signs=signs;
        if(const auto ledger=engine_v3::project_host_binding_ledger(
            receipts,context,fixed_population,anchor.candidate_identity,anchor_evidence.ticket)) {
            for(const auto& row:ledger->ledger.rows) {
                if(row.binding_id!="rgsml.reference-match.binding.loudness.l01"||
                   !row.corrective||row.protected_component||!row.required_in_k||
                   !row.candidate_z||!row.desired_z)continue;
                const double residual=*row.desired_z-*row.candidate_z;
                if(!std::isfinite(residual)||std::abs(residual)<1e-6)continue;
                for(std::size_t j=0;j<inventory->bindings.size();++j) {
                    const auto& binding=inventory->bindings[j];
                    if(binding.request.slot!=Slot::input_gain||
                       binding.request.field!=m09_frozen::NativeField::gain_db)continue;
                    const int direction=residual>0.0?1:-1;
                    const double room=direction>0?binding.transform.upper()-binding.initial_physical:
                        binding.initial_physical-binding.transform.lower();
                    double radius=(std::min)(radii[j],room);
                    if(direction>0) {
                        const auto headroom=engine_v3::iso_headroom_gain_radius(
                            radius,anchor_evidence.full_m16_peak,context.ceiling);
                        if(!headroom)continue;
                        radius=*headroom;
                    }
                    if(std::isfinite(radius)&&radius>0.0) {
                        v3_radii[j]=radius;v3_signs[j]=direction;
                    }
                }
            }
        }
        const auto probes=engine_v3::multi_secant_probes(
            baseline,anchor,*inventory,v3_radii,v3_signs);
        if(!probes||probes->size()!=inventory->bindings.size()+1U)return {};
        std::vector<std::string> tickets;
        tickets.reserve(probes->size());
        tickets.push_back(anchor_evidence.ticket);
        std::vector<m10_frozen::ExactCacheBytes> excluded;
        for(const auto& entry:request.stream)
            if(entry.candidate&&entry.candidate->candidate_identity!=anchor.candidate_identity)
                excluded.push_back(entry.candidate->candidate_identity);
        for(std::size_t i=1;i<probes->size();++i) {
            if(stopped()||refinement_issues>=route_limit)return {};
            const auto before=refinement_issues;
            const auto measured=measure_once((*probes)[i]);
            accounting.v3_probes+=refinement_issues-before;
            if(!measured||!experimental_receipt_usable(*measured,(*probes)[i]))return {};
            tickets.push_back(measured->ticket);
        }
        accounting.nomination_projection_cap=18U*inventory->bindings.size();
        const auto nomination=engine_v3::nominate_multi_secant(
            baseline,anchor,*inventory,v3_radii,request.permissions,owners,fixed_population,
            context,receipts,tickets,cancellation,v3_signs,excluded,nullptr,{},false,false,false,
            &accounting.nomination_projections);
        if(!nomination||stopped()||nomination->draft.candidate_identity==anchor.candidate_identity)return {};
        const auto before=refinement_issues;
        const auto measured=measure_once(nomination->draft);
        accounting.v3_nomination+=refinement_issues-before;
        if(!measured||!experimental_receipt_usable(*measured,nomination->draft))return {};
        return ExperimentalCandidate{nomination->draft,*measured};
    };

    std::optional<ExperimentalCandidate> v21,v3;
    if(kind!=ExperimentalSearchKind::v21) {
        accounting.v3_cap=(std::min)(refinement_limit,inventory->bindings.size()+1U);
        route_limit=accounting.v3_cap;
        v3=run_v3();
    }
    if(kind!=ExperimentalSearchKind::v3&&!stopped()) {
        // Release unused V3 allocation only after that route has terminated.
        // Retain its actual charges and the independent fresh reserve.
        accounting.v3_cap=accounting.v3_probes+accounting.v3_nomination;
        accounting.v21_cap=refinement_limit-accounting.v3_cap;
        route_limit=refinement_issues+accounting.v21_cap;
        const auto before=refinement_issues;
        v21=run_v21();
        accounting.v21_attempts=refinement_issues-before;
    }
    if(!accounting.reconciled())return {};
    if(stopped()){out.cancelled=true;return out;}
    auto selected=ExperimentalCandidate{anchor,anchor_evidence};
    auto selected_total=assess_host_final_proposal(
        EngineFinalProposal{{anchor,anchor_evidence.ticket},{anchor,anchor_evidence.ticket},*inventory},
        baseline,owners,fixed_population,context,request.permissions,receipts);
    if(!selected_total)return {};
    const auto consider_route=[&](const std::optional<ExperimentalCandidate>& candidate)->bool {
        if(!candidate)return true;
        const auto assessed=assess_host_final_proposal(
            EngineFinalProposal{{anchor,anchor_evidence.ticket},
                {candidate->draft,candidate->evidence.ticket},*inventory},
            baseline,owners,fixed_population,context,request.permissions,receipts);
        if(!assessed)return false;
        if(choose_final_diagnostic(selected_total->candidate_total,assessed->candidate_total)==
           SearchFinalChoice::refined) {
            selected=*candidate;
            selected_total=assessed;
        }
        return true;
    };
    if(!consider_route(v21)||!consider_route(v3))return {};
    if(selected.draft.candidate_identity==anchor.candidate_identity) {
        out.no_improvement=true;
        return out;
    }
    out.host_strategy_proposal=std::make_shared<const HostStrategyProposal>(HostStrategyProposal{
        anchor,selected.draft,anchor_evidence.ticket,selected.evidence.ticket,*inventory});
    return out;
}
} // namespace rgsml::app::l3_automatch::canonical
