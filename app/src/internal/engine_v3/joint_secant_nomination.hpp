#pragma once
#include "host_gain_residual_nomination.hpp"
#include "../l3_canonical_host_final_assessment.hpp"

namespace rgsml::app::l3_automatch::engine_v3 {

// Local secant hypothesis, not a native measurement. Three actual
// host observations identify two independent coordinate directions.
// Retain the entire required K and the original Fixed domain weights.
struct JointSecantNomination final {
    canonical::CandidateDraft draft;
    double gain_delta{},threshold_delta{},best_observed{},predicted{};
    std::size_t projections{},guard_refused{};
    std::array<std::size_t,4> cells{};
    [[nodiscard]] constexpr bool authorizes_apply()const noexcept{return false;}
};

[[nodiscard]] inline std::optional<JointSecantNomination> nominate_joint_secant(
    const canonical::Baseline& baseline,const canonical::CandidateDraft& center,
    const canonical::CoordinateInventory& inventory,std::size_t gi,std::size_t ti,
    double probe,const canonical::SeedPermissions& permissions,
    const m10_frozen::P2NativeProductWorkerScope& owners,const m11_frozen::NativeFixedPopulation& fixed,
    const canonical::QualificationContext& context,
    const canonical::HostReceiptStore<canonical::NativeDraftQualification>& receipts,
    const std::array<std::string,3>& tickets,const std::atomic<bool>* cancellation=nullptr) {
    namespace c=canonical;
    const auto stopped=[&]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    if(stopped()||!std::isfinite(probe)||probe==0.0||std::abs(probe)>1.0||
       gi>=inventory.bindings.size()||ti>=inventory.bindings.size())return {};
    const auto current=c::qualification_context(owners,fixed,context.generation,context.amount,context.requested,context.ceiling);
    const auto gate=m11_frozen::assess_native_fixed_targets(fixed,context.amount,context.requested);
    if(!current||!current->matches(context)||!gate.valid_current||
       !gate.corrective[1]||!gate.corrective[3])return {};
    const auto allowed=c::direct_endpoint_permissions(permissions,gate.corrective);
    const auto pair=matched_gain_threshold_drafts(baseline,center,inventory,gi,ti,probe,allowed);
    if(!pair)return {};
    const std::array<const c::CandidateDraft*,3> graphs{&center,&pair->gain_only,&pair->translated};
    std::vector<ReceiptBindingLedger> ledgers;
    std::array<double,3> actual{};
    const auto fixedCost=m10_frozen::diagnostic_native_target_loss(fixed,fixed.measured_fixed,context.amount,gate.corrective);
    if(!fixedCost.valid_measured())return {};
    for(std::size_t i=0;i<graphs.size();++i){
        if(!c::direct_endpoint_candidate_permitted(baseline,*graphs[i],allowed,gate.corrective))return {};
        const auto job=c::NativeDraftJob::recreate(baseline,*graphs[i],owners);
        const auto ticket=job?c::qualification_ticket(*job,owners,context.generation,fixed.exact_fixed_ticket):std::nullopt;
        if(!ticket||*ticket!=tickets[i])return {};
        auto l=project_host_binding_ledger(receipts,context,fixed,graphs[i]->candidate_identity,tickets[i]);
        if(!l)return {};
        const auto score=m10_frozen::balanced_native_target_loss(fixedCost,l->ledger.authoritative_cost);
        if(!score)return {};
        actual[i]=*score;ledgers.push_back(std::move(*l));
    }
    const auto guards=m11_frozen::bind_native_fixed_to_candidate(fixed,fixed.measured_fixed,context.amount);
    const auto& rows=ledgers[0].ledger.rows;
    if(!guards||guards->size()!=rows.size()||ledgers[1].ledger.rows.size()!=rows.size()||
       ledgers[2].ledger.rows.size()!=rows.size())return {};
    struct Cell {std::size_t domain;double z,g,t,target,scale,mass;bool active; m11_frozen::ProtectedComponent guard;};
    std::vector<Cell> cells;
    std::array<std::size_t,4> counts{};
    for(std::size_t k=0;k<rows.size();++k){
        const auto& x=rows[k];const auto& y=ledgers[1].ledger.rows[k];const auto& z=ledgers[2].ledger.rows[k];
        const auto same=[&](const BindingResidualRow& other){
            return x.binding_id==other.binding_id&&x.component==other.component&&
                x.exact_feature_dependency==other.exact_feature_dependency&&x.support==other.support&&
                x.required_in_k==other.required_in_k&&x.protected_component==other.protected_component&&
                x.desired_z==other.desired_z&&x.scale==other.scale&&x.configured_mass==other.configured_mass;
        };
        if(!same(y)||!same(z))return {};
        if(!x.required_in_k)continue;
        if(!x.candidate_z||!y.candidate_z||!z.candidate_z||!x.desired_z||x.scale<=0.0)return {};
        const auto d=static_cast<std::size_t>(x.domain);
        if(d>=4U)return {};
        cells.push_back({d,*x.candidate_z,*y.candidate_z-*x.candidate_z,*z.candidate_z-*y.candidate_z,
            *x.desired_z,x.scale,x.support*x.configured_mass,x.corrective&&!x.protected_component,(*guards)[k]});
        ++counts[d];
    }
    const auto score=[&](double g,double t)->std::optional<double>{
        std::array<double,4> loss{},mass{};
        for(const auto& cell:cells){
            const double value=cell.z+g*cell.g+t*cell.t;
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
            sum+=loss[d]/mass[d]/scale;scaleSum+=scale;++n;
        }
        if(!n||!std::isfinite(sum))return {};
        const auto count=static_cast<double>(n);
        return (sum/count)*(scaleSum/count);
    };
    // Require exact reconstruction (within numeric tolerance) of all
    // observed costs before considering any unmeasured direction.
    const std::array<std::array<double,2>,3> locations{{{0,0},{1,0},{1,1}}};
    for(std::size_t i=0;i<locations.size();++i){
        const auto reconstructed=score(locations[i][0],locations[i][1]);
        if(!reconstructed||std::abs(*reconstructed-actual[i])>1e-8*(1.0+actual[i]))return {};
    }
    const double best=*std::min_element(actual.begin(),actual.end());
    std::optional<JointSecantNomination> selected;
    std::size_t projections=0U,refused=0U;
    for(int g=-4;g<=4;++g)for(int t=-4;t<=4;++t){
        if(stopped())return {};
        if((g==0&&t==0)||(g==4&&(t==0||t==4)))continue;
        const double a=static_cast<double>(g)/4.0,b=static_cast<double>(t)/4.0;
        ++projections;
        const auto predicted=score(a,b);
        if(!predicted){++refused;continue;}
        if(*predicted+1e-12>=(selected?selected->predicted:best))continue;
        const auto gu=inventory.bindings[gi].transform.to_normalized(inventory.bindings[gi].initial_physical+a*probe);
        const auto tu=inventory.bindings[ti].transform.to_normalized(inventory.bindings[ti].initial_physical+b*probe);
        if(!gu||!tu)continue;
        std::vector<double> u;for(const auto& coordinate:inventory.bindings)u.push_back(coordinate.initial_u);
        u[gi]=*gu;u[ti]=*tu;
        const auto draft=c::decode_coordinates(baseline,center,inventory,u);
        if(!draft||!c::direct_endpoint_candidate_permitted(baseline,*draft,allowed,gate.corrective)||
           std::any_of(graphs.begin(),graphs.end(),[&](const auto* d){return d->candidate_identity==draft->candidate_identity;}))continue;
        selected=JointSecantNomination{*draft,a*probe,b*probe,best,*predicted,0U,0U,counts};
    }
    if(selected){selected->projections=projections;selected->guard_refused=refused;}
    return selected;
}
} // namespace rgsml::app::l3_automatch::engine_v3
