#pragma once
#include "joint_secant_nomination.hpp"
#include "iso_loudness_projection.hpp"

namespace rgsml::app::l3_automatch::engine_v3 {

// Research-only bounded independent-axis model. Physical radii are
// explicit per coordinate; no assumption of parameter commutation.
struct MultiSecantNomination final {
    canonical::CandidateDraft draft;
    std::vector<double> fractions;
    double best_observed{},predicted{};
    std::size_t projections{},guard_refused{};
    std::array<std::size_t,4> cells{};
    // Raw domain losses and Fixed normalizers at the nominated point.
    // Diagnostics only: never change the ranking or the host budget.
    std::array<std::optional<double>,4> projected_domain_loss{},fixed_domain_loss{};
    std::optional<double> iso_target_lufs{},iso_predicted_lufs{},iso_best_tds{},iso_predicted_tds{};
    [[nodiscard]] constexpr bool authorizes_apply()const noexcept{return false;}
};

// Explicit bounded radius expansion for an already admitted coordinate
// inventory. No target-oracle inspection and no wider native permissions.
// A positive probe must remain representable; negative projected fractions
// still use the ordinary typed decoder and can be refused at a bound.
[[nodiscard]] inline std::optional<std::vector<double>> expanded_multi_secant_radii(
    const canonical::CoordinateInventory& inventory,const std::vector<double>& radii,double factor) {
    if(radii.size()!=inventory.bindings.size()||radii.empty()||
       !std::isfinite(factor)||factor<1.0||factor>2.0)return {};
    std::vector<double> result;result.reserve(radii.size());
    for(std::size_t j=0;j<radii.size();++j){
        const auto& b=inventory.bindings[j];
        const double room=b.transform.upper()-b.initial_physical;
        if(!std::isfinite(radii[j])||radii[j]<=0.0||!std::isfinite(room)||
           room<radii[j]-1e-12)return {};
        const double radius=(std::min)(factor*radii[j],room);
        if(!std::isfinite(radius)||radius<=0.0||
           !b.transform.to_normalized(b.initial_physical+radius))return {};
        result.push_back(radius);
    }
    return result;
}

[[nodiscard]] inline std::optional<canonical::CandidateDraft> multi_secant_draft(
    const canonical::Baseline& baseline,const canonical::CandidateDraft& center,
    const canonical::CoordinateInventory& inventory,const std::vector<double>& radii,
    const std::vector<double>& fractions) {
    namespace c=canonical;
    const auto n=inventory.bindings.size();
    if(n<2U||n>8U||radii.size()!=n||fractions.size()!=n||
       inventory.center_identity!=center.candidate_identity||
       !c::exact_coordinate_draft_current(baseline,center))return {};
    std::vector<double> u;u.reserve(n);
    for(std::size_t j=0;j<n;++j){
        const auto& binding=inventory.bindings[j];
        if(!std::isfinite(radii[j])||radii[j]<=0.0||
           !std::isfinite(fractions[j])||std::abs(fractions[j])>1.0)return {};
        if(fractions[j]==0.0){u.push_back(binding.initial_u);continue;}
        const auto v=binding.transform.to_normalized(binding.initial_physical+radii[j]*fractions[j]);
        if(!v)return {};
        u.push_back(*v);
    }
    return c::decode_coordinates(baseline,center,inventory,u);
}

[[nodiscard]] inline std::optional<std::vector<canonical::CandidateDraft>> multi_secant_probes(
    const canonical::Baseline& baseline,const canonical::CandidateDraft& center,
    const canonical::CoordinateInventory& inventory,const std::vector<double>& radii,
    const std::vector<int>& signs={}) {
    const auto n=inventory.bindings.size();
    if(n<2U||n>8U||radii.size()!=n||(!signs.empty()&&signs.size()!=n))return {};
    for(int sign:signs)if(sign!=1&&sign!=-1)return {};
    std::vector<canonical::CandidateDraft> graphs{center};
    for(std::size_t j=0;j<n;++j){
        std::vector<double> direction(n,0.0);direction[j]=signs.empty()?1.0:static_cast<double>(signs[j]);
        auto graph=multi_secant_draft(baseline,center,inventory,radii,direction);
        if(!graph||std::any_of(graphs.begin(),graphs.end(),[&](const auto& g){
            return g.candidate_identity==graph->candidate_identity;}))return {};
        graphs.push_back(std::move(*graph));
    }
    return graphs;
}

// Opt-in coexistence only: a retained user P2 is never an editable axis
// in this model. Use the existing fixed-topology P2 ownership contract.
[[nodiscard]] inline bool multi_secant_retained_p2_allowed(
    const canonical::Baseline& baseline,const canonical::CandidateDraft& draft,
    const canonical::CoordinateInventory& inventory,const canonical::SeedPermissions& permissions,
    bool retain_p2,bool edit_drive=false) {
    namespace c=canonical;
    if(!baseline.inventory.has_p2())return !edit_drive;
    if(edit_drive){
        if(!retain_p2||!permissions.allow_ordinary_additions||!permissions.allow_payload_change[6]||
           permissions.allow_activation[6]||draft.chain.instances().size()!=baseline.chain.instances().size()||
           draft.bindings.size()!=baseline.bindings.size())return false;
        const auto i=*baseline.inventory.positions[6];
        if(i>=draft.bindings.size()||!baseline.chain.instances()[i].active()||
           baseline.chain.instances()[i]!=draft.chain.instances()[i]||
           baseline.bindings[i].instance_id!=draft.bindings[i].instance_id)return false;
        const auto* a=std::get_if<dsp::StreamingTruePeakLimiterParameters>(&baseline.bindings[i].parameters);
        const auto* b=std::get_if<dsp::StreamingTruePeakLimiterParameters>(&draft.bindings[i].parameters);
        if(!a||!b||a->ceiling_db_tp()!=b->ceiling_db_tp()||a->margin_percent()!=b->margin_percent())return false;
        std::size_t count=0;
        for(const auto& item:inventory.bindings)if(item.request.slot==c::Slot::p2){
            if(item.request.instance!=baseline.bindings[i].instance_id||
               item.request.field!=m09_frozen::NativeField::p2_drive_db)return false;
            ++count;
        }
        return count==1U||(count==0U&&a->drive_db()==b->drive_db());
    }
    return retain_p2&&!permissions.allow_ordinary_additions&&
        c::protected_product_p2_permissions(baseline.inventory,permissions)&&
        c::protected_product_p2_unchanged(baseline,draft)&&
        std::none_of(inventory.bindings.begin(),inventory.bindings.end(),[](const auto& b){
            return b.request.slot==c::Slot::p2;
        });
}

[[nodiscard]] inline std::optional<MultiSecantNomination> nominate_multi_secant(
    const canonical::Baseline& baseline,const canonical::CandidateDraft& center,
    const canonical::CoordinateInventory& inventory,const std::vector<double>& radii,
    const canonical::SeedPermissions& permissions,
    const m10_frozen::P2NativeProductWorkerScope& owners,const m11_frozen::NativeFixedPopulation& fixed,
    const canonical::QualificationContext& context,
    const canonical::HostReceiptStore<canonical::NativeDraftQualification>& receipts,
    const std::vector<std::string>& tickets,const std::atomic<bool>* cancellation=nullptr,
    const std::vector<int>& signs={},const std::vector<m10_frozen::ExactCacheBytes>& excluded={},
    const MultiSecantNomination* feedback=nullptr,const std::string& feedback_ticket={},bool retain_p2=false,bool edit_drive=false,
    bool iso_level=false,std::size_t* observed_projections=nullptr) {
    if(observed_projections)*observed_projections=0U;
    namespace c=canonical;
    const auto stopped=[&]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    const auto n=inventory.bindings.size();
    if(stopped()||n<2U||n>8U||tickets.size()!=n+1U||
       !multi_secant_retained_p2_allowed(baseline,center,inventory,permissions,retain_p2,edit_drive))return {};
    const auto current=c::qualification_context(owners,fixed,context.generation,context.amount,context.requested,context.ceiling);
    const auto gate=m11_frozen::assess_native_fixed_targets(fixed,context.amount,context.requested);
    if(!current||!current->matches(context)||!gate.valid_current)return {};
    const auto allowed=c::direct_endpoint_permissions(permissions,gate.corrective);
    if(iso_level&&(feedback||signs.size()!=n||retain_p2||edit_drive))return {};
    const auto graphs=multi_secant_probes(baseline,center,inventory,radii,signs);
    if(!graphs)return {};
    const auto fixedCost=m10_frozen::diagnostic_native_target_loss(fixed,fixed.measured_fixed,context.amount,gate.corrective);
    if(!fixedCost.valid_measured())return {};
    std::vector<ReceiptBindingLedger> ledgers;
    std::vector<double> actual,levels;
    for(std::size_t i=0;i<graphs->size();++i){
        if(stopped()||!multi_secant_retained_p2_allowed(baseline,(*graphs)[i],inventory,permissions,retain_p2,edit_drive)||
           !c::direct_endpoint_candidate_permitted(baseline,(*graphs)[i],allowed,gate.corrective))return {};
        const auto job=c::NativeDraftJob::recreate(baseline,(*graphs)[i],owners);
        const auto ticket=job?c::qualification_ticket(*job,owners,context.generation,fixed.exact_fixed_ticket):std::nullopt;
        if(!ticket||*ticket!=tickets[i])return {};
        auto l=project_host_binding_ledger(receipts,context,fixed,(*graphs)[i].candidate_identity,tickets[i]);
        if(!l)return {};
        const auto cost=m10_frozen::balanced_native_target_loss(fixedCost,l->ledger.authoritative_cost);
        if(!cost)return {};
        if(iso_level){
            const auto receipt=receipts.find_unique([&](const auto& observed){
                return observed.ticket==tickets[i]&&observed.candidate_identity==(*graphs)[i].candidate_identity&&
                    observed.context&&observed.context->matches(context)&&observed.admissible_diagnostic();
            });
            if(!receipt||!receipt->integrated_lufs||!std::isfinite(*receipt->integrated_lufs))return {};
            levels.push_back(*receipt->integrated_lufs);
        }
        actual.push_back(*cost);ledgers.push_back(std::move(*l));
    }
    std::optional<ReceiptBindingLedger> feedback_ledger;
    if(feedback){
        if(feedback->fractions.size()!=n||feedback_ticket.empty())return {};
        const auto recreated=multi_secant_draft(baseline,center,inventory,radii,feedback->fractions);
        if(!recreated||recreated->candidate_identity!=feedback->draft.candidate_identity||
           !multi_secant_retained_p2_allowed(baseline,*recreated,inventory,permissions,retain_p2,edit_drive)||
           !c::direct_endpoint_candidate_permitted(baseline,*recreated,allowed,gate.corrective))return {};
        feedback_ledger=project_host_binding_ledger(receipts,context,fixed,recreated->candidate_identity,feedback_ticket);
        if(!feedback_ledger)return {};
    }else if(!feedback_ticket.empty())return {};
    // Minimum-norm cross-term basis: preserves the anchor and all measured
    // single-axis endpoints. One mixed receipt identifies only one direction
    // in the interaction space, not a full Hessian.
    const auto interaction_basis=[](const std::vector<double>& u,const std::vector<double>& v){
        double sum=0.0;
        for(std::size_t i=0;i<u.size();++i)for(std::size_t j=i+1U;j<u.size();++j)
            sum+=(u[i]*u[j])*(v[i]*v[j]);
        return sum;
    };
    const double feedback_norm=feedback?interaction_basis(feedback->fractions,feedback->fractions):0.0;
    if(feedback&&(!std::isfinite(feedback_norm)||feedback_norm<1e-12))return {};
    const auto guards=m11_frozen::bind_native_fixed_to_candidate(fixed,fixed.measured_fixed,context.amount);
    const auto& rows=ledgers.front().ledger.rows;
    if(!guards||guards->size()!=rows.size())return {};
    for(const auto& l:ledgers)if(l.ledger.rows.size()!=rows.size())return {};
    if(feedback_ledger&&feedback_ledger->ledger.rows.size()!=rows.size())return {};
    struct Cell {std::size_t domain;double z,target,scale,mass;bool active;
        m11_frozen::ProtectedComponent guard;std::vector<double> delta;double feedback_residual{};};
    std::vector<Cell> cells;
    std::array<std::size_t,4> counts{};
    for(std::size_t k=0;k<rows.size();++k){
        const auto& x=rows[k];
        const auto same=[&](const BindingResidualRow& other){
            return x.binding_id==other.binding_id&&x.component==other.component&&
                x.domain==other.domain&&x.exact_feature_dependency==other.exact_feature_dependency&&
                x.support==other.support&&x.required_in_k==other.required_in_k&&
                x.protected_component==other.protected_component&&x.corrective==other.corrective&&
                x.desired_z==other.desired_z&&x.scale==other.scale&&x.configured_mass==other.configured_mass;
        };
        for(const auto& l:ledgers)if(!same(l.ledger.rows[k]))return {};
        if(feedback_ledger&&!same(feedback_ledger->ledger.rows[k]))return {};
        if(!x.required_in_k)continue;
        if(!x.candidate_z||!x.desired_z||x.scale<=0.0)return {};
        const auto d=static_cast<std::size_t>(x.domain);
        if(d>=4U)return {};
        Cell cell{d,*x.candidate_z,*x.desired_z,x.scale,x.support*x.configured_mass,
            x.corrective&&!x.protected_component,(*guards)[k],{}};
        for(std::size_t j=0;j<n;++j){
            const auto& y=ledgers[j+1U].ledger.rows[k];
            if(!y.candidate_z)return {};
            cell.delta.push_back((*y.candidate_z-*x.candidate_z)*(signs.empty()?1.0:static_cast<double>(signs[j])));
        }
        if(feedback_ledger){
            const auto& measured=feedback_ledger->ledger.rows[k];
            if(!measured.candidate_z)return {};
            double linear=cell.z;
            for(std::size_t j=0;j<n;++j)linear+=feedback->fractions[j]*cell.delta[j];
            cell.feedback_residual=*measured.candidate_z-linear;
            if(!std::isfinite(cell.feedback_residual))return {};
        }
        cells.push_back(std::move(cell));++counts[d];
    }
    const auto score=[&](const std::vector<double>& u,
        std::array<std::optional<double>,4>* domains=nullptr)->std::optional<double>{
        std::array<double,4> loss{},mass{};
        const double factor=feedback?interaction_basis(u,feedback->fractions)/feedback_norm:0.0;
        if(!std::isfinite(factor)||(feedback&&std::abs(factor)>1.0+1e-12))return {};
        for(const auto& cell:cells){
            double value=cell.z;
            for(std::size_t j=0;j<u.size();++j)value+=u[j]*cell.delta[j];
            if(feedback)value+=factor*cell.feedback_residual;
            if(!std::isfinite(value))return {};
            if(cell.guard.protected_by_m11_mask){
                auto projected=cell.guard;projected.candidate_z=value;
                const auto excess=m11_frozen::protected_v1_excess(projected);
                if(!excess||*excess>projected.artistic_soft_margin+1e-10)return {};
            }
            if(cell.active){
                loss[cell.domain]+=cell.mass*robust_residual_loss((value-cell.target)/cell.scale);
                mass[cell.domain]+=cell.mass;
            }
        }
        double sum=0.0,scaleSum=0.0;std::size_t n=0U;
        for(std::size_t d=0;d<4U;++d){
            if(fixedCost.domain_loss[d].has_value()!=(mass[d]>0.0))return {};
            if(!fixedCost.domain_loss[d])continue;
            const double scale=(std::max)(1.0,*fixedCost.domain_loss[d]);
            const double domain=loss[d]/mass[d];
            if(domains)(*domains)[d]=domain;
            sum+=domain/scale;scaleSum+=scale;++n;
        }
        if(!n||!std::isfinite(sum))return {};
        const auto count=static_cast<double>(n);
        return (sum/count)*(scaleSum/count);
    };

    for(std::size_t i=0;i<actual.size();++i){
        std::vector<double> location(n,0.0);if(i)location[i-1U]=signs.empty()?1.0:static_cast<double>(signs[i-1U]);
        std::array<std::optional<double>,4> reconstructed_domains{};
        const auto reconstructed=score(location,&reconstructed_domains);
        if(!reconstructed||std::abs(*reconstructed-actual[i])>1e-8*(1.0+actual[i]))return {};
        // Record per-domain reconstruction below without adding native renders.
        for(std::size_t d=0;d<4U;++d){
            const auto& measured=ledgers[i].ledger.authoritative_cost.domain_loss[d];
            const auto& predicted=reconstructed_domains[d];
            if(measured.has_value()!=predicted.has_value()||
               (measured&&std::abs(*measured-*predicted)>1e-8*(1.0+std::abs(*measured))))return {};
        }
    }
    const auto bestIt=std::min_element(actual.begin(),actual.end());
    double best=*bestIt;
    std::vector<double> incumbent(n,0.0);
    auto bestIndex=static_cast<std::size_t>(std::distance(actual.begin(),bestIt));
    std::vector<double> level_slopes;
    std::optional<std::size_t> gain_axis;
    double best_iso=0.0;
    if(iso_level){
        for(std::size_t j=0;j<n;++j){
            level_slopes.push_back((levels[j+1U]-levels[0])*static_cast<double>(signs[j]));
            if(inventory.bindings[j].request.slot==c::Slot::input_gain&&
               inventory.bindings[j].request.field==m09_frozen::NativeField::gain_db){
                if(gain_axis)return {};
                gain_axis=j;
            }
        }
        if(!gain_axis||std::abs(level_slopes[*gain_axis])<1e-6)return {};
        const auto anchor_cost=iso_tds_cost(fixedCost.domain_loss,ledgers.front().ledger.authoritative_cost.domain_loss);
        if(!anchor_cost)return {};
        bestIndex=0U;best_iso=*anchor_cost;
        // An observed point may be eligible within tolerance, not exactly
        // on the linear iso-level surface. Use it as benchmark, start
        // continuous projection from the exact anchor (zero fractions).
        for(std::size_t i=1;i<actual.size();++i){
            const auto value=iso_tds_cost(fixedCost.domain_loss,ledgers[i].ledger.authoritative_cost.domain_loss);
            if(!value)return {};
            if(iso_level_within(levels[i],levels[0])&&*value<best_iso){bestIndex=i;best_iso=*value;}
        }
        best=actual[bestIndex];
    }else if(bestIndex)incumbent[bestIndex-1U]=signs.empty()?1.0:static_cast<double>(signs[bestIndex-1U]);
    if(feedback_ledger){
        std::array<std::optional<double>,4> reconstructed{};
        const auto cost=score(feedback->fractions,&reconstructed);
        const auto actual_feedback=m10_frozen::balanced_native_target_loss(fixedCost,feedback_ledger->ledger.authoritative_cost);
        if(!cost||!actual_feedback||std::abs(*cost-*actual_feedback)>1e-8*(1.0+std::abs(*actual_feedback)))return {};
        for(std::size_t d=0;d<4U;++d){
            const auto& a=reconstructed[d];const auto& b=feedback_ledger->ledger.authoritative_cost.domain_loss[d];
            if(a.has_value()!=b.has_value()||(a&&std::abs(*a-*b)>1e-8*(1.0+std::abs(*b))))return {};
        }
        if(*actual_feedback<best){best=*actual_feedback;incumbent=feedback->fractions;}
    }
    std::optional<MultiSecantNomination> selected;
    std::size_t projections=0U,refused=0U;
    // Two deterministic coordinate sweeps, nine fractions per axis.
    // O(N) score evaluations, not a 9^N grid; no global-optimum claim.
    for(std::size_t sweep=0;sweep<2U;++sweep){
        bool improved=false;
        for(std::size_t j=0;j<n;++j){
            if(iso_level&&j==*gain_axis)continue;
            auto next=incumbent;
            for(int step=-4;step<=4;++step){
                if(stopped())return {};
                auto trial=incumbent;trial[j]=static_cast<double>(step)/4.0;
                // For a reflected probe, keep the search on its measured side.
                // The opposite full-radius endpoint failed admission.
                if(!signs.empty()&&signs[j]<0&&trial[j]>0.0)continue;
                if(iso_level){
                    const auto projected=iso_project_gain(trial,level_slopes,signs,*gain_axis,levels[0],levels[0]);
                    if(!projected)continue;
                    trial=*projected;
                }
                if(trial==incumbent)continue;
                ++projections;
                if(observed_projections)*observed_projections=projections;
                std::array<std::optional<double>,4> projected_domains{};
                const auto predicted=score(trial,&projected_domains);
                if(!predicted){++refused;continue;}
                const auto tds=iso_level?iso_tds_cost(fixedCost.domain_loss,projected_domains):std::optional<double>{};
                if(iso_level){
                    if(!tds||*tds+1e-12>=(selected?*selected->iso_predicted_tds:best_iso))continue;
                }else if(*predicted+1e-12>=(selected?selected->predicted:best))continue;
                auto draft=multi_secant_draft(baseline,center,inventory,radii,trial);
                if(!draft||!multi_secant_retained_p2_allowed(baseline,*draft,inventory,permissions,retain_p2,edit_drive)||
                   !c::direct_endpoint_candidate_permitted(baseline,*draft,allowed,gate.corrective)||
                   std::any_of(graphs->begin(),graphs->end(),[&](const auto& g){return g.candidate_identity==draft->candidate_identity;})||
                   std::find(excluded.begin(),excluded.end(),draft->candidate_identity)!=excluded.end())continue;
                next=trial;improved=true;
                selected=MultiSecantNomination{std::move(*draft),trial,best,*predicted,0U,0U,counts,
                    projected_domains,fixedCost.domain_loss};
                if(iso_level){
                    double predicted_level=levels[0];
                    for(std::size_t k=0;k<n;++k)predicted_level+=trial[k]*level_slopes[k];
                    if(!iso_level_within(predicted_level,levels[0]))return {};
                    selected->iso_target_lufs=levels[0];selected->iso_predicted_lufs=predicted_level;
                    selected->iso_best_tds=best_iso;selected->iso_predicted_tds=*tds;
                }
            }
            incumbent=std::move(next);
        }
        if(!improved)break;
    }
    if(selected){selected->projections=projections;selected->guard_refused=refused;}
    return selected;
}
} // namespace rgsml::app::l3_automatch::engine_v3
