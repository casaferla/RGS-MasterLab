#pragma once
// Existing frozen top2 solver with an actual preserved-terminal native
// evaluator. M09 remains responsible for decoding every artistic graph;
// no callback may manufacture a measured J.
#include "l3_m10_preserved_native_search.hpp"
#include "l3_m10_frozen_refinement_batch.hpp"
#include <bit>

namespace rgsml::app::l3_automatch::m10_frozen {
// Recovery changes only coordinates with a distinct immutable reference.
[[nodiscard]] inline std::optional<std::vector<double>> contract_native_seed(
    std::span<const double> initial,std::span<const ActiveReferenceCoordinate> anchors,double fraction)
{
    if(initial.size()!=anchors.size()||!std::isfinite(fraction)||fraction<=0.0||fraction>=1.0)return {};
    std::vector<double> u(initial.begin(),initial.end());
    bool changed=false;
    for(std::size_t j=0;j<u.size();++j) {
        const auto& anchor=anchors[j];
        if(anchor.current_u!=initial[j]||!std::isfinite(initial[j])||
           initial[j]<0.0||initial[j]>1.0||!std::isfinite(anchor.immutable_reference_u)||
           anchor.immutable_reference_u<0.0||anchor.immutable_reference_u>1.0)return {};
        u[j]=anchor.immutable_reference_u+fraction*(initial[j]-anchor.immutable_reference_u);
        changed|=u[j]!=initial[j];
    }
    if(!changed)return {};
    return u;
}
struct PreservedNativeTrial final {
    PreservedNativeGraph graph;
    ExactExecutionCacheKey key;
    AuthoritativeCostInput constraints;
    bool exact_current_typed_graph_preflight_passed{};
    // Exact typed seed coordinate roles, in canonical inventory order.
    // 0 Tonal, 1 Gain, 2 owned P2, 3 Dynamics, 4 Stereo. Scheduling only.
    std::vector<unsigned> coordinate_roles{};
};
template<class BuildTypedTrial,class ResolveOriginalTriple>
[[nodiscard]] inline RefinementBatchResult
run_preserved_native_top2(
    std::span<const SeedTrial> seeds,
    std::span<const std::vector<Coordinate>> inventories,
    std::uint32_t attempts_before_seeds,
    const PreservedNativeSearchEnvironment& env,
    BuildTypedTrial&& build_trial,
    ResolveOriginalTriple&& resolve_original,
    const std::atomic<bool>* cancellation=nullptr)
{
    RefinementBatchResult invalid;
    invalid.reason=RefinementBatchReason::invalid_inventory;
    if(seeds.size()!=inventories.size())return invalid;
    std::vector<std::vector<Coordinate>> sorted;
    sorted.reserve(inventories.size());
    for(const auto& inventory:inventories) {
        auto canonical=m10_sort_exact_inventory(inventory);
        if(!canonical)return invalid;
        sorted.push_back(std::move(*canonical));
    }
    // A numerical seed accepted from a previous run must correspond
    // to the exact canonical trial and current original source owner.
    for(std::size_t i=0;i<seeds.size();++i) {
        const auto& seed=seeds[i];
        if(seed.kind!=SeedTrialKind::attempted_complete&&
           seed.kind!=SeedTrialKind::completed_cache_hit)continue;
        if(!seed.frozen_measured||!seed.frozen_measured->native_prediction)return invalid;
        const auto& prediction=*seed.frozen_measured->native_prediction;
        std::vector<double> u;
        for(const auto& c:sorted[i])u.push_back(c.normalized_u);
        const auto ticket=m10_exact_native_trial_ticket(
            seed.exact_combined_top32_ordinal,sorted[i],u);
        const m05m06_real::SourceIdentity identity{
            prediction.candidate_resource_identity,prediction.candidate_generation,true};
        if(!ticket||prediction.exact_candidate_ticket!=*ticket||
           prediction.exact_m07_generation!=env.generation||
           prediction.exact_execution_graph_content.empty()||
           !authentic_product_candidate_identity(identity,env.owners.current_owner,*ticket))
            return invalid;
    }
    // Keep a separate genuine incumbent for EACH selected topology.
    // Do not prune a locally improving path merely because another
    // topology is currently better globally. An exact cost lower bound
    // cannot win the CURRENT/MINUS/PLUS comparison, including ties.
    std::vector<std::optional<MeasuredOrderKey>> incumbents;
    incumbents.reserve(seeds.size());
    for(const auto& seed:seeds)incumbents.push_back(seed.frozen_measured);
    return run_frozen_top2_refinements(
        seeds,sorted,attempts_before_seeds,
        env.owners.current_qt_product_epoch_and_m09_m11_attested,
        [&](std::size_t ordinal,const std::vector<double>& u,bool allow_new) {
            const auto refused=[](){
                return Evaluation{EvaluationKind::preflight_rejected,{}};
            };
            const auto seed=std::find_if(seeds.begin(),seeds.end(),
                [ordinal](const auto& item){
                    return item.exact_combined_top32_ordinal==ordinal;
                });
            if(seed==seeds.end())return refused();
            const auto index=static_cast<std::size_t>(seed-seeds.begin());
            auto ticket=m10_exact_native_trial_ticket(ordinal,sorted[index],u);
            if(!ticket)return refused();
            auto trial=std::invoke(build_trial,ordinal,sorted[index],u);
            if(!trial)return refused();
            const auto& cost=trial->constraints;
            auto& incumbent=incumbents[index];
            if(trial->exact_current_typed_graph_preflight_passed&&incumbent&&
               native_cost_bound_cannot_beat(cost.active_coordinates,cost.active_owned_modules,
                   cost.enabled_artistic_bands,*incumbent))return refused();
            auto event=evaluate_preserved_native_cached(env,trial->graph,std::move(*ticket),
                std::move(trial->key),std::move(trial->constraints),
                trial->exact_current_typed_graph_preflight_passed,allow_new,
                [&](const M10P2FullNativeEvidence& measured){
                    return std::invoke(resolve_original,ordinal,measured);
                },cancellation);
            if(event.measured&&valid_key(*event.measured)&&
               (!incumbent||compare_measured(*event.measured,*incumbent)<0))
                incumbent=event.measured;
            return event;
        },cancellation);
}
// Product quality scheduling, NOT an alternative objective or authority.
// The graph is already legally bound by M09. A mask describes capabilities,
// not achieved quality; only full native measurements may rank incumbents.
struct ProductQualitySeed final {
    std::size_t index{};
    unsigned domains{};
    bool gain_and_p2{};
    unsigned modules{}; // exact typed role mask, separate from domain mask
};
[[nodiscard]] inline unsigned product_quality_domain_mask(const PreservedNativeGraph& graph)
{
    unsigned mask=0;
    for(const auto& b:graph.bindings) {
        if(const auto* eq=std::get_if<dsp::ParametricEqParameters>(&b.parameters)) {
            for(const auto& band:eq->bands()) {
                if(!band.enabled())continue;
                mask|=band.routing()==dsp::EqRouting::SIDE?4U:1U;
            }
        } else if(std::holds_alternative<dsp::DynamicEqParameters>(b.parameters)||
                  std::holds_alternative<dsp::CompressorParameters>(b.parameters)||
                  std::holds_alternative<dsp::TransientShaperParameters>(b.parameters))mask|=2U;
        else if(std::holds_alternative<dsp::StereoMsParameters>(b.parameters))mask|=4U;
        else if(std::holds_alternative<dsp::GainParameters>(b.parameters)||
                std::holds_alternative<dsp::StreamingTruePeakLimiterParameters>(b.parameters))mask|=8U;
    }
    return mask;
}
// Actual typed capability, with separate compressor/transient/dynamic
// and SIDE EQ/imager bits. Presence is NOT proof of useful action.
[[nodiscard]] inline unsigned product_quality_module_mask(const PreservedNativeGraph& graph)
{
    unsigned mask=0;
    for(const auto& b:graph.bindings) {
        if(const auto* eq=std::get_if<dsp::ParametricEqParameters>(&b.parameters)) {
            for(const auto& band:eq->bands())if(band.enabled())
                mask|=band.routing()==dsp::EqRouting::SIDE?16U:1U;
        } else if(std::holds_alternative<dsp::DynamicEqParameters>(b.parameters))mask|=2U;
        else if(std::holds_alternative<dsp::CompressorParameters>(b.parameters))mask|=4U;
        else if(std::holds_alternative<dsp::TransientShaperParameters>(b.parameters))mask|=8U;
        else if(std::holds_alternative<dsp::StereoMsParameters>(b.parameters))mask|=32U;
        else if(std::holds_alternative<dsp::GainParameters>(b.parameters))mask|=64U;
        else if(std::holds_alternative<dsp::StreamingTruePeakLimiterParameters>(b.parameters))mask|=128U;
    }
    return mask;
}
// Reserve broad legal combinations and individual-domain anchors, then
// fill with distinct domain masks. Stable seed order resolves all ties.
[[nodiscard]] inline std::vector<std::size_t> product_quality_seed_order(
    std::span<const ProductQualitySeed> seeds,unsigned requested,
    std::size_t incumbent,std::size_t limit)
{
    std::vector<std::size_t> out;
    std::vector<unsigned> used_masks;
    unsigned represented=0;
    for(const auto& s:seeds)if(s.index==incumbent)represented|=s.modules;
    const auto add=[&](const ProductQualitySeed& s,bool novel_module=false) {
        const unsigned m=s.domains&requested;
        if(out.size()>=limit||!m||s.index==incumbent||
           std::find(out.begin(),out.end(),s.index)!=out.end()||
           (!novel_module&&std::find(used_masks.begin(),used_masks.end(),m)!=used_masks.end()))return;
        out.push_back(s.index);used_masks.push_back(m);represented|=s.modules;
    };
    for(int width=4;width>=2;--width) {
        for(const auto& s:seeds)if(std::popcount(s.domains&requested)==width) {
            const auto before=out.size();add(s);
            if(out.size()!=before)break;
        }
    }
    // Loudness may require a limiter to make the desired gain physically
    // feasible. Prefer the actual Gain+P2 family over a bare Gain seed.
    if(requested&8U)for(const auto& s:seeds)if(s.gain_and_p2&&(s.domains&requested)==8U) {
        const auto before=out.size();add(s);
        if(out.size()!=before)break;
    }
    // Reserve scarce evaluation slots for actual unrepresented artistic
    // module families, even if their domain is already represented.
    // Prefer a broad combination containing the module, while preserving
    // a real loudness anchor. No new legality or availability authority.
    for(const auto& [module,domain]:std::array<std::pair<unsigned,unsigned>,3>{{{4U,2U},{8U,2U},{32U,4U}}}) {
        if(!(requested&domain)||(represented&module)||out.size()>=limit)continue;
        const ProductQualitySeed* best=nullptr;
        for(const auto& s:seeds) {
            if(!(s.modules&module)||!(s.domains&requested)||s.index==incumbent||
               std::find(out.begin(),out.end(),s.index)!=out.end())continue;
            if(!best||std::popcount(s.domains&requested)>std::popcount(best->domains&requested))best=&s;
        }
        if(best)add(*best,true);
    }
    for(unsigned bit:{8U,2U,4U,1U}) {
        if(!(requested&bit))continue;
        for(const auto& s:seeds)if((s.domains&requested)==bit) {
            const auto before=out.size();add(s);
            if(out.size()!=before)break;
        }
    }
    for(const auto& s:seeds)add(s);
    return out;
}
// Independently contract non-loudness coordinates, retain the authorized
// P2 seed and choose a Gain strength from a measured loudness incumbent.
// No payload transplant or coordinate rebasing; same immutable anchors.
[[nodiscard]] inline std::optional<std::vector<double>> mixed_quality_seed(
    std::span<const double> initial,std::span<const ActiveReferenceCoordinate> anchors,
    std::span<const unsigned> roles,double gain_fraction,double artistic_fraction)
{
    if(initial.size()!=anchors.size()||initial.size()!=roles.size()||
       !std::isfinite(gain_fraction)||gain_fraction<0.0||gain_fraction>1.0||
       !std::isfinite(artistic_fraction)||artistic_fraction<0.0||artistic_fraction>1.0)
        return {};
    std::vector<double> u(initial.begin(),initial.end());
    bool gain=false,p2=false,artistic=false;
    for(std::size_t j=0;j<u.size();++j) {
        const auto& a=anchors[j];
        if(a.current_u!=initial[j]||!std::isfinite(initial[j])||
           initial[j]<0.0||initial[j]>1.0||!std::isfinite(a.immutable_reference_u)||
           a.immutable_reference_u<0.0||a.immutable_reference_u>1.0||roles[j]>4U)return {};
        gain|=roles[j]==1U;p2|=roles[j]==2U;artistic|=roles[j]==0U||roles[j]==3U||roles[j]==4U;
        const double f=roles[j]==1U?gain_fraction:roles[j]==2U?1.0:artistic_fraction;
        if(f!=1.0)u[j]=a.immutable_reference_u+f*(initial[j]-a.immutable_reference_u);
    }
    if(!gain||!p2||!artistic)return {};
    return u;
}
// Propose a single domain strength using its immutable seed direction.
// Every other coordinate remains the exact measured center, including
// previous frequency/Q refinements and the Gain/P2 pair. Only change
// coordinates with a nonneutral seed direction; never reset neutral ones.
[[nodiscard]] inline std::optional<std::vector<double>> quality_domain_strength(
    std::span<const double> initial,std::span<const ActiveReferenceCoordinate> anchors,
    std::span<const unsigned> roles,std::span<const double> center,
    unsigned role,double fraction)
{
    if(initial.size()!=anchors.size()||initial.size()!=roles.size()||
       initial.size()!=center.size()||(role!=0U&&role!=3U&&role!=4U)||
       !std::isfinite(fraction)||fraction<0.0||fraction>1.0)return {};
    std::vector<double> out(center.begin(),center.end());
    bool changed=false;
    for(std::size_t j=0;j<out.size();++j) {
        const auto& a=anchors[j];
        if(a.current_u!=initial[j]||!std::isfinite(initial[j])||
           initial[j]<0.0||initial[j]>1.0||!std::isfinite(a.immutable_reference_u)||
           a.immutable_reference_u<0.0||a.immutable_reference_u>1.0||
           !std::isfinite(center[j])||center[j]<0.0||center[j]>1.0||roles[j]>4U)return {};
        if(roles[j]!=role||initial[j]==a.immutable_reference_u)continue;
        const double value=a.immutable_reference_u+fraction*(initial[j]-a.immutable_reference_u);
        changed|=value!=out[j];out[j]=value;
    }
    if(!changed)return {};
    return out;
}
// Deterministic late local search criterion, not a physical gate.
// Only applied after two coordinate pairs have been considered.
[[nodiscard]] inline bool product_local_marginal_plateau(double before,double after) noexcept
{
    if(!std::isfinite(before)||!std::isfinite(after)||before<0.0||after<0.0||after>before)return false;
    return before-after<=0.001*std::max(1.0,before);
}
// Product v6: find a feasible point before committing to expensive
// unconstrained seed ranking. Never treat a failed trial as an incumbent.
// All proposals keep the immutable selected inventory and exact ticket.
template<class BuildTypedTrial,class ResolveOriginalTriple>
[[nodiscard]] inline RefinementBatchResult run_product_feasibility_search(
    std::span<const std::size_t> ordinals,
    std::span<const std::vector<Coordinate>> inventories,
    std::uint32_t attempted_before,const PreservedNativeSearchEnvironment& env,
    BuildTypedTrial&& build_trial,ResolveOriginalTriple&& resolve_original,
    const std::atomic<bool>* cancellation)
{
    RefinementBatchResult out;
    out.total_attempted=attempted_before;
    if(env.performance)env.performance->product_recovery_v2=true;
    const auto cancelled=[&](){return cancellation&&cancellation->load(std::memory_order_acquire);};
    // Bound total fresh attempts independently of the frozen global cap.
    // Preserve the v2 feasibility path; spare capacity may explore other
    // selected multidomain topologies once a genuine incumbent exists.
    const auto local_limit=attempted_before+std::min<std::uint32_t>(
        60U,kMaxRenderAnalyzeAttempts-attempted_before);
    std::vector<std::optional<Outcome>> topology_best(ordinals.size());
    // Record evaluated proposals even on rejection: avoid repeated native
    // work at identical coordinates (failed results are not score caches).
    std::vector<std::vector<std::vector<double>>> proposals(ordinals.size());
    // Physical attempts retire in solver order, including a second
    // already-dispatched attempt when the first reveals invalid evidence.
    const auto retire_probe=[&](std::size_t index,const std::vector<double>& u,
        bool recovery,Evaluation event) {
        const auto ordinal=ordinals[index];
        const auto& inventory=inventories[index];
        if(event.kind==EvaluationKind::attempted_complete||
           event.kind==EvaluationKind::attempted_failure) {
            ++out.total_attempted;
            if(recovery&&env.performance)++env.performance->recovery_attempted;
        }
        if(out.reason==RefinementBatchReason::invalid_evaluation)return;
        if(event.kind!=EvaluationKind::attempted_complete&&
           event.kind!=EvaluationKind::completed_cache_hit)return;
        if(!event.measured||!event.measured->native_prediction||!valid_key(*event.measured)) {
            out.reason=RefinementBatchReason::invalid_evaluation;
            out.winning_refinement_index.reset();
            return;
        }
        if(recovery&&env.performance)++env.performance->recovery_admitted;
        Outcome admitted;
        admitted.coordinates=inventory;
        for(std::size_t j=0;j<u.size();++j)admitted.coordinates[j].normalized_u=u[j];
        admitted.winner=std::move(*event.measured);
        admitted.attempted_total=out.total_attempted;
        auto& local=topology_best[index];
        if(!local||compare_measured(admitted.winner,local->winner)<0)local=admitted;
        if(out.winning_refinement_index&&
           compare_measured(admitted.winner,out.candidate_refinements[
                *out.winning_refinement_index].numerical.winner)>=0)return;
        out.candidate_refinements.push_back({index,ordinal,std::move(admitted)});
        out.winning_refinement_index=out.candidate_refinements.size()-1;
        out.reason=RefinementBatchReason::complete;
    };
    const auto probe=[&](std::size_t index,const std::vector<double>& u,bool recovery) {
        if(cancelled()||out.total_attempted>=local_limit||
           out.reason==RefinementBatchReason::invalid_evaluation)return;
        auto& seen=proposals[index];
        if(std::find(seen.begin(),seen.end(),u)!=seen.end())return;
        seen.push_back(u);
        const auto ordinal=ordinals[index];
        const auto& inventory=inventories[index];
        auto ticket=m10_exact_native_trial_ticket(ordinal,inventory,u);
        auto trial=std::invoke(build_trial,ordinal,inventory,u);
        if(!ticket||!trial)return;
        auto event=evaluate_preserved_native_cached(env,trial->graph,std::move(*ticket),
            std::move(trial->key),std::move(trial->constraints),
            trial->exact_current_typed_graph_preflight_passed,true,
            [&](const M10P2FullNativeEvidence& measured){
                return std::invoke(resolve_original,ordinal,measured);
            },cancellation);
        retire_probe(index,u,recovery,std::move(event));
    };
    // Only mandatory independent proposals may invoke this seam.
    // Same topology is legal if the two exact proposals differ; no
    // first-feasible speculation or adaptive-center speculation.
    const auto probe_independent_pair=[&](std::size_t i,const std::vector<double>& a,
        std::size_t j,const std::vector<double>& b,bool fixed_center=false) {
        if(!env.candidate_pair_runtime||(i==j&&a==b)||cancelled()||
           out.reason==RefinementBatchReason::invalid_evaluation||
           out.total_attempted>=local_limit||local_limit-out.total_attempted<2)return false;
        const auto unseen=[&](std::size_t k,const std::vector<double>& u){
            const auto& seen=proposals[k];
            return std::find(seen.begin(),seen.end(),u)==seen.end();
        };
        if(!unseen(i,a)||!unseen(j,b))return false;
        auto ta=m10_exact_native_trial_ticket(ordinals[i],inventories[i],a);
        auto tb=m10_exact_native_trial_ticket(ordinals[j],inventories[j],b);
        auto left=std::invoke(build_trial,ordinals[i],inventories[i],a);
        auto right=std::invoke(build_trial,ordinals[j],inventories[j],b);
        if(!ta||!tb||!left||!right)return false;
        auto pa=prepare_preserved_native_evaluation(env,left->graph,std::move(*ta),
            std::move(left->key),std::move(left->constraints),
            left->exact_current_typed_graph_preflight_passed,cancellation);
        auto pb=prepare_preserved_native_evaluation(env,right->graph,std::move(*tb),
            std::move(right->key),std::move(right->constraints),
            right->exact_current_typed_graph_preflight_passed,cancellation);
        if(!pa||!pb)return false;
        auto pair=evaluate_preserved_native_pair_for_qualification(env,left->graph,*pa,
            right->graph,*pb,local_limit-out.total_attempted,
            [&](std::size_t lane,const M10P2FullNativeEvidence& measured){
                return std::invoke(resolve_original,ordinals[lane==0?i:j],measured);
            },cancellation);
        if(!pair)return false;
        if(i==j&&env.performance)++env.performance->same_topology_candidate_pairs;
        if(fixed_center&&env.performance)++env.performance->fixed_center_candidate_pairs;
        proposals[i].push_back(a);
        proposals[j].push_back(b);
        retire_probe(i,a,true,std::move((*pair)[0]));
        retire_probe(j,b,true,std::move((*pair)[1]));
        return true;
    };
    // A list of proposal coordinates from an immutable seed or a frozen
    // center is independent of intermediate scores. Preserve adjacency,
    // deduplication and the original serial fallback order. Never batch
    // across a caller's adaptive update/plateau boundary.
    const auto probe_fixed_proposals=[&](std::size_t index,
        const std::vector<std::vector<double>>& points,bool fixed_center=false) {
        for(std::size_t k=0;k<points.size();) {
            if(cancelled()||out.reason==RefinementBatchReason::invalid_evaluation||
               out.total_attempted>=local_limit)break;
            if(env.candidate_pair_runtime&&k+1<points.size()&&
               probe_independent_pair(index,points[k],index,points[k+1],fixed_center)){
                k+=2;continue;
            }
            probe(index,points[k],true);
            ++k;
        }
    };
    const auto invalid=[&](){return out.reason==RefinementBatchReason::invalid_evaluation;};
    const auto values=[&](std::size_t i){
        std::vector<double> u;
        for(const auto& c:inventories[i])u.push_back(c.normalized_u);
        return u;
    };
    const auto at_fraction=[&](std::size_t i,double fraction)->std::optional<std::vector<double>> {
        auto initial=values(i);
        if(fraction==1.0)return initial;
        const auto trial=std::invoke(build_trial,ordinals[i],inventories[i],initial);
        if(!trial)return {};
        return contract_native_seed(initial,trial->constraints.active_coordinates,fraction);
    };
    const auto early=std::min<std::size_t>(8U,ordinals.size());
    for(double fraction:std::array<double,2>{0.0625,0.03125}) {
        for(std::size_t i=0;i<early&&!out.winning_refinement_index&&!cancelled()&&!invalid();++i) {
            if(const auto u=at_fraction(i,fraction))probe(i,*u,true);
        }
        if(out.winning_refinement_index||cancelled()||invalid())break;
    }
    // If conservative probes fail, evaluate each original ranked seed
    // at most once, stopping on the first genuine admissible candidate.
    for(std::size_t i=0;i<ordinals.size()&&!out.winning_refinement_index&&!cancelled()&&!invalid();++i)
        probe(i,values(i),false);
    if(out.winning_refinement_index&&!cancelled()&&!invalid()) {
        const auto index=out.candidate_refinements[*out.winning_refinement_index].original_seed_trial_index;
        // Improve along the actual seed direction. Rejected points never
        // replace the feasible incumbent; try other fractions even if one fails.
        for(double fraction:std::array<double,4>{0.125,0.25,0.5,1.0}) {
            if(cancelled()||invalid())break;
            if(const auto u=at_fraction(index,fraction)) {
                const auto& incumbent=out.candidate_refinements[*out.winning_refinement_index].numerical.coordinates;
                bool identical=u->size()==incumbent.size();
                for(std::size_t j=0;j<u->size()&&identical;++j)identical=(*u)[j]==incumbent[j].normalized_u;
                if(!identical)probe(index,*u,true);
            }
        }
        // On multidomain jobs reserve evaluation capacity for competing
        // graphs before local coordinate refinement. Single-domain jobs
        // retain their original bounded local pass.
        const auto first_trial=std::invoke(build_trial,ordinals[index],inventories[index],values(index));
        const bool multi=first_trial&&std::count(first_trial->constraints.m08_corrective_mask.begin(),
            first_trial->constraints.m08_corrective_mask.end(),true)>1;
        const auto local_coordinates=multi?0U:4U;
        for(std::size_t j=0;j<std::min<std::size_t>(local_coordinates,inventories[index].size())&&!cancelled()&&!invalid();++j) {
            std::vector<double> center;
            for(const auto& c:out.candidate_refinements[*out.winning_refinement_index].numerical.coordinates)
                center.push_back(c.normalized_u);
            std::vector<std::vector<double>> directions;
            for(double sign:std::array<double,2>{-1.0,1.0}) {
                auto u=center;
                u[j]+=sign*0.03125;
                if(u[j]>=0.0&&u[j]<=1.0)directions.push_back(std::move(u));
            }
            probe_fixed_proposals(index,directions,true);
        }
    }
    // Quality First: do not spend the entire search on tiny contractions
    // of one graph. Explore already authorized combinations across domains,
    // then refine the two best independently measured topologies.
    if(out.winning_refinement_index&&!cancelled()&&!invalid()) {
        const auto incumbent_index=out.candidate_refinements[*out.winning_refinement_index].original_seed_trial_index;
        const auto initial=std::invoke(build_trial,ordinals[incumbent_index],
            inventories[incumbent_index],values(incumbent_index));
        unsigned requested=0;
        if(initial)for(std::size_t d=0;d<4;++d)
            if(initial->constraints.m08_corrective_mask[d])requested|=1U<<d;
        if(std::popcount(requested)>1) {
            std::vector<ProductQualitySeed> seeds;
            for(std::size_t i=0;i<ordinals.size()&&!cancelled()&&!invalid();++i) {
                const auto trial=std::invoke(build_trial,ordinals[i],inventories[i],values(i));
                if(trial&&trial->exact_current_typed_graph_preflight_passed) {
                    bool gain=false,p2=false;
                    for(const auto& b:trial->graph.bindings) {
                        gain|=std::holds_alternative<dsp::GainParameters>(b.parameters);
                        p2|=std::holds_alternative<dsp::StreamingTruePeakLimiterParameters>(b.parameters);
                    }
                    seeds.push_back({i,product_quality_domain_mask(trial->graph),gain&&p2,
                        product_quality_module_mask(trial->graph)});
                }
            }
            const auto alternatives=product_quality_seed_order(seeds,requested,incumbent_index,7U);
            // Two deterministic passes at useful strengths. Preserve the
            // current feasible candidate even if every alternative fails.
            for(double fraction:std::array<double,2>{0.25,0.75}) {
                for(std::size_t k=0;k<alternatives.size();) {
                    if(cancelled()||invalid()||out.total_attempted>=local_limit)break;
                    const auto i=alternatives[k];
                    const auto u=at_fraction(i,fraction);
                    if(u&&env.candidate_pair_runtime&&k+1<alternatives.size()){
                        const auto j=alternatives[k+1];
                        const auto v=at_fraction(j,fraction);
                        if(v&&probe_independent_pair(i,*u,j,*v)){k+=2;continue;}
                    }
                    if(u)probe(i,*u,true);
                    ++k;
                }
                if(cancelled()||invalid()||out.total_attempted>=local_limit)break;
            }
            // Use the best measured pure loudness topology as a strength
            // guide, not as evidence for a different graph. The seed bank
            // Gain is linear about 0 dB; compare exact normalized anchors
            // before transferring its fraction to another legal topology.
            std::optional<std::size_t> loudness_index;
            for(const auto& s:seeds) {
                if(!s.gain_and_p2||s.domains!=8U||!topology_best[s.index])continue;
                if(!loudness_index||compare_measured(topology_best[s.index]->winner,
                    topology_best[*loudness_index]->winner)<0)loudness_index=s.index;
            }
            if(loudness_index&&!cancelled()&&!invalid()) {
                const auto k=*loudness_index;
                // Refine the strength guide before spending full renders on
                // mixed graphs. These proposals are deduplicated later.
                std::vector<std::vector<double>> guide_points;
                for(double f:{0.875,1.0})
                    if(const auto u=at_fraction(k,f))guide_points.push_back(*u);
                probe_fixed_proposals(k,guide_points);
                const auto base=values(k);
                const auto guide=std::invoke(build_trial,ordinals[k],inventories[k],base);
                if(!cancelled()&&!invalid()&&guide&&guide->coordinate_roles.size()==base.size()&&
                   guide->constraints.active_coordinates.size()==base.size()&&
                   std::count(guide->coordinate_roles.begin(),guide->coordinate_roles.end(),1U)==1) {
                    const auto j=static_cast<std::size_t>(std::find(guide->coordinate_roles.begin(),
                        guide->coordinate_roles.end(),1U)-guide->coordinate_roles.begin());
                    const auto a=guide->constraints.active_coordinates[j].immutable_reference_u;
                    const auto delta=base[j]-a;
                    const auto measured=topology_best[k]->coordinates[j].normalized_u;
                    if(delta!=0.0&&std::isfinite(measured)) {
                        const auto fraction=std::clamp((measured-a)/delta,0.0,1.0);
                        std::size_t explored=0;
                        // Mixed search: first broad legal graph, then a
                        // graph with a different actual module inventory.
                        // Avoid spending the second slot on another EQ
                        // prefix of the same module combination.
                        std::vector<unsigned> mixed_module_masks;
                        for(const auto& s:seeds) {
                            if(explored>=2U||cancelled()||invalid()||out.total_attempted>=local_limit)break;
                            if(!s.gain_and_p2||std::popcount(s.domains&requested)<2||
                               std::find(mixed_module_masks.begin(),mixed_module_masks.end(),s.modules)!=mixed_module_masks.end())continue;
                            const auto seed=values(s.index);
                            const auto trial=std::invoke(build_trial,ordinals[s.index],inventories[s.index],seed);
                            if(!trial||trial->coordinate_roles.size()!=seed.size()||
                               trial->constraints.active_coordinates.size()!=seed.size()||
                               std::count(trial->coordinate_roles.begin(),trial->coordinate_roles.end(),1U)!=1)continue;
                            const auto g=static_cast<std::size_t>(std::find(trial->coordinate_roles.begin(),
                                trial->coordinate_roles.end(),1U)-trial->coordinate_roles.begin());
                            if(seed[g]!=base[j]||trial->constraints.active_coordinates[g].immutable_reference_u!=a)
                                continue;
                            ++explored;mixed_module_masks.push_back(s.modules);
                            std::vector<std::vector<double>> mixed_points;
                            for(double artistic:{0.125,0.25,0.375})
                                if(const auto u=mixed_quality_seed(seed,trial->constraints.active_coordinates,
                                    trial->coordinate_roles,fraction,artistic))mixed_points.push_back(*u);
                            probe_fixed_proposals(s.index,mixed_points);
                        }
                    }
                }
            }
            std::vector<std::size_t> ranked;
            for(std::size_t i=0;i<topology_best.size();++i)
                if(topology_best[i])ranked.push_back(i);
            std::stable_sort(ranked.begin(),ranked.end(),[&](auto a,auto b){
                return compare_measured(topology_best[a]->winner,topology_best[b]->winner)<0;
            });
            if(ranked.size()>2U)ranked.resize(2U);
            bool domain_refined=false;
            for(const auto i:ranked) {
                if(cancelled()||invalid()||out.total_attempted>=local_limit)break;
                const auto seed=values(i);
                const auto trial=std::invoke(build_trial,ordinals[i],inventories[i],seed);
                const bool mixed=trial&&trial->coordinate_roles.size()==seed.size()&&
                    std::popcount(product_quality_domain_mask(trial->graph)&requested)>1&&
                    std::find(trial->coordinate_roles.begin(),trial->coordinate_roles.end(),1U)!=trial->coordinate_roles.end()&&
                    std::find(trial->coordinate_roles.begin(),trial->coordinate_roles.end(),2U)!=trial->coordinate_roles.end();
                if(mixed) {
                    // Replace the uniformly scaled probes on the best
                    // mixed graph with independent domain strength trials.
                    // Try a weaker and stronger correction before a second
                    // stronger point; never replace a measured incumbent
                    // with a rejected or worse candidate.
                    if(domain_refined)continue;
                    domain_refined=true;
                    for(unsigned role:{0U,3U,4U}) {
                        const unsigned bit=role==0U?1U:role==3U?2U:4U;
                        if(!(requested&bit))continue;
                        for(double strength:{0.125,0.375,0.50,0.625}) {
                            if(cancelled()||invalid()||out.total_attempted>=local_limit)break;
                            std::vector<double> center;
                            for(const auto& coordinate:topology_best[i]->coordinates)
                                center.push_back(coordinate.normalized_u);
                            if(const auto u=quality_domain_strength(seed,trial->constraints.active_coordinates,
                                trial->coordinate_roles,center,role,strength))probe(i,*u,true);
                        }
                    }
                } else {
                    std::vector<std::vector<double>> strength_points;
                    for(double fraction:std::array<double,3>{0.5,1.0,0.875})
                        if(const auto u=at_fraction(i,fraction))strength_points.push_back(*u);
                    probe_fixed_proposals(i,strength_points);
                }
            }
            // Keep each topology's own measured center, never copy the
            // coordinate vector of a different graph. Halve step on plateau.
            for(double step:std::array<double,2>{0.0625,0.03125}) {
                // Domain-strength search replaces the second fine pass.
                if(domain_refined&&step==0.03125)break;
                for(const auto i:ranked) {
                    if(cancelled()||invalid()||out.total_attempted>=local_limit)break;
                    const auto& inventory=inventories[i];
                    // One coordinate per distinct semantic node first:
                    // do not spend every probe on the first EQ band while
                    // a compressor, imager or Gain is never perturbed.
                    std::vector<std::size_t> coordinates;
                    for(std::size_t j=0;j<inventory.size()&&coordinates.size()<3U;++j)
                        if(std::none_of(coordinates.begin(),coordinates.end(),[&](auto k){
                            return inventory[k].semantic_node_id==inventory[j].semantic_node_id;
                        }))coordinates.push_back(j);
                    for(std::size_t j=0;j<inventory.size()&&coordinates.size()<3U;++j)
                        if(std::find(coordinates.begin(),coordinates.end(),j)==coordinates.end())
                            coordinates.push_back(j);
                    unsigned consecutive_small=0;
                    for(const auto j:coordinates) {
                        if(cancelled()||invalid()||out.total_attempted>=local_limit)break;
                        const double prior_j=topology_best[i]->winner.total_j;
                        std::vector<double> center;
                        for(const auto& coordinate:topology_best[i]->coordinates)
                            center.push_back(coordinate.normalized_u);
                        std::vector<std::vector<double>> directions;
                        for(double sign:{-1.0,1.0}) {
                            auto u=center;u[j]+=sign*step;
                            if(u[j]>=0.0&&u[j]<=1.0)directions.push_back(std::move(u));
                        }
                        probe_fixed_proposals(i,directions,true);
                        if(product_local_marginal_plateau(prior_j,topology_best[i]->winner.total_j))
                            ++consecutive_small;
                        else consecutive_small=0;
                        if(consecutive_small>=2U)break;
                    }
                }
            }
        }
    }
    if(cancelled()) {
        out.reason=RefinementBatchReason::cancelled;
        out.winning_refinement_index.reset();
    } else if(out.total_attempted>=kMaxRenderAnalyzeAttempts&&out.winning_refinement_index)
        out.reason=RefinementBatchReason::budget_exhausted;
    return out;
}
// Execute the selected combined seeds using exactly the same evaluator
// that will refine them. No unmeasured seed may enter the top-two list.
template<class BuildTypedTrial,class ResolveOriginalTriple>
[[nodiscard]] inline RefinementBatchResult
run_preserved_native_seed_and_refinement(
    std::span<const std::size_t> ordered_ordinals,
    std::span<const std::vector<Coordinate>> inventories,
    std::uint32_t attempts_before_seeds,
    const PreservedNativeSearchEnvironment& env,
    BuildTypedTrial&& build_trial,
    ResolveOriginalTriple&& resolve_original,
    const std::atomic<bool>* cancellation=nullptr)
{
    RefinementBatchResult result;
    result.reason=RefinementBatchReason::invalid_inventory;
    result.total_attempted=attempts_before_seeds;
    if(ordered_ordinals.empty()||ordered_ordinals.size()>32U||
       ordered_ordinals.size()!=inventories.size()||
       attempts_before_seeds>kMaxRenderAnalyzeAttempts)
        return result;
    std::vector<std::vector<Coordinate>> sorted;
    sorted.reserve(inventories.size());
    for(std::size_t i=0;i<inventories.size();++i) {
        if(std::find(ordered_ordinals.begin(),ordered_ordinals.begin()+i,
                     ordered_ordinals[i])!=ordered_ordinals.begin()+i)return result;
        auto inventory=m10_sort_exact_inventory(inventories[i]);
        if(!inventory)return result;
        sorted.push_back(std::move(*inventory));
    }
    if(env.product_recovery_v2)
        return run_product_feasibility_search(ordered_ordinals,sorted,attempts_before_seeds,
            env,build_trial,resolve_original,cancellation);
    std::vector<SeedTrial> seeds;
    seeds.reserve(sorted.size());
    for(std::size_t i=0;i<sorted.size();++i) {
        if(cancellation&&cancellation->load(std::memory_order_acquire)) {
            result.reason=RefinementBatchReason::cancelled;
            return result;
        }
        const auto ordinal=ordered_ordinals[i];
        std::vector<double> u;
        u.reserve(sorted[i].size());
        for(const auto& c:sorted[i])u.push_back(c.normalized_u);
        auto ticket=m10_exact_native_trial_ticket(ordinal,sorted[i],u);
        auto trial=std::invoke(build_trial,ordinal,sorted[i],u);
        Evaluation event;
        if(ticket&&trial)
            event=evaluate_preserved_native_cached(
                env,trial->graph,std::move(*ticket),std::move(trial->key),
                std::move(trial->constraints),trial->exact_current_typed_graph_preflight_passed,
                result.total_attempted<kMaxRenderAnalyzeAttempts,
                [&](const M10P2FullNativeEvidence& measured){
                    return std::invoke(resolve_original,ordinal,measured);
                },cancellation);
        SeedTrial seed;
        seed.exact_combined_top32_ordinal=ordinal;
        switch(event.kind) {
        case EvaluationKind::attempted_complete:
            ++result.total_attempted;
            seed.kind=SeedTrialKind::attempted_complete;break;
        case EvaluationKind::attempted_failure:
            ++result.total_attempted;
            seed.kind=SeedTrialKind::attempted_failure;break;
        case EvaluationKind::completed_cache_hit:
            seed.kind=SeedTrialKind::completed_cache_hit;break;
        case EvaluationKind::preflight_rejected:
            seed.kind=SeedTrialKind::preflight_rejected;break;
        case EvaluationKind::needs_new_attempt:
            result.reason=RefinementBatchReason::seed_attempt_budget_exceeded;
            return result;
        }
        if(seed.kind==SeedTrialKind::attempted_complete||
           seed.kind==SeedTrialKind::completed_cache_hit) {
            if(!event.measured||!event.measured->native_prediction||
               !valid_key(*event.measured)) {
                result.reason=RefinementBatchReason::invalid_seed_trial;
                return result;
            }
            seed.frozen_measured=std::move(event.measured);
            seed.exact_current_candidate_and_dependency_attested=true;
            seed.all_hard_constraints_passed=true;
        }
        seeds.push_back(std::move(seed));
    }
    auto normal=run_preserved_native_top2(
        seeds,sorted,attempts_before_seeds,env,build_trial,resolve_original,cancellation);
    // Product recovery v1: the frozen top32/top2 search stays unchanged.
    // Only if all original seeds failed admission, try a bounded
    // contraction toward their immutable reference coordinates.
    // Do not reinterpret a failed score as a measured J or weaken M11.
    if(normal.reason!=RefinementBatchReason::no_complete_seed_or_stale_source||
       normal.total_attempted!=result.total_attempted||!env.performance||
       env.performance->native_cost_reasons[static_cast<std::size_t>(
           P2NativeCostReason::m08_or_m11_safety_rejected)]==0U)
        return normal;
    constexpr std::size_t max_recovery_topologies=4U;
    constexpr std::array<double,3> fractions{0.5,0.25,0.125};
    std::vector<std::size_t> recovery;
    for(std::size_t i=0;i<seeds.size()&&recovery.size()<max_recovery_topologies;++i) {
        if(seeds[i].kind==SeedTrialKind::attempted_failure&&!sorted[i].empty())
            recovery.push_back(i);
    }
    for(double fraction:fractions) {
        for(const auto index:recovery) {
            if(cancellation&&cancellation->load(std::memory_order_acquire)) {
                normal.reason=RefinementBatchReason::cancelled;
                normal.winning_refinement_index.reset();
                return normal;
            }
            if(normal.total_attempted>=kMaxRenderAnalyzeAttempts) {
                if(normal.winning_refinement_index)normal.reason=RefinementBatchReason::budget_exhausted;
                return normal;
            }
            const auto ordinal=ordered_ordinals[index];
            const auto& inventory=sorted[index];
            std::vector<double> initial;
            initial.reserve(inventory.size());
            for(const auto& c:inventory)initial.push_back(c.normalized_u);
            const auto seed_trial=std::invoke(build_trial,ordinal,inventory,initial);
            if(!seed_trial)continue;
            const auto contracted=contract_native_seed(initial,seed_trial->constraints.active_coordinates,fraction);
            if(!contracted)continue;
            const auto& u=*contracted;
            auto ticket=m10_exact_native_trial_ticket(ordinal,inventory,u);
            auto trial=std::invoke(build_trial,ordinal,inventory,u);
            if(!ticket||!trial)continue;
            auto event=evaluate_preserved_native_cached(env,trial->graph,std::move(*ticket),
                std::move(trial->key),std::move(trial->constraints),
                trial->exact_current_typed_graph_preflight_passed,true,
                [&](const M10P2FullNativeEvidence& measured){
                    return std::invoke(resolve_original,ordinal,measured);
                },cancellation);
            if(event.kind==EvaluationKind::attempted_complete||
               event.kind==EvaluationKind::attempted_failure) {
                ++normal.total_attempted;
                ++env.performance->recovery_attempted;
            }
            if(event.kind!=EvaluationKind::attempted_complete&&
               event.kind!=EvaluationKind::completed_cache_hit)continue;
            if(!event.measured||!event.measured->native_prediction||!valid_key(*event.measured)) {
                normal.reason=RefinementBatchReason::invalid_evaluation;
                normal.winning_refinement_index.reset();
                return normal;
            }
            ++env.performance->recovery_admitted;
            Outcome admitted;
            admitted.coordinates=inventory;
            for(std::size_t j=0;j<u.size();++j)admitted.coordinates[j].normalized_u=u[j];
            admitted.winner=std::move(*event.measured);
            admitted.attempted_total=normal.total_attempted;
            normal.candidate_refinements.push_back({index,ordinal,std::move(admitted)});
            const auto k=normal.candidate_refinements.size()-1;
            if(!normal.winning_refinement_index||
               compare_measured(normal.candidate_refinements[k].numerical.winner,
                   normal.candidate_refinements[*normal.winning_refinement_index].numerical.winner)<0)
                normal.winning_refinement_index=k;
        }
        // First admissible contraction tier wins on actual measured J.
        // No unbounded descent is launched from a recovered seed.
        if(normal.winning_refinement_index) {
            normal.reason=RefinementBatchReason::complete;
            break;
        }
    }
    if(cancellation&&cancellation->load(std::memory_order_acquire)) {
        normal.reason=RefinementBatchReason::cancelled;
        normal.winning_refinement_index.reset();
    }
    return normal;
}
} // namespace rgsml::app::l3_automatch::m10_frozen
