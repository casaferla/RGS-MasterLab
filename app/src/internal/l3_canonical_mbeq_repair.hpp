#pragma once
#include "l3_canonical_search_coordinates.hpp"
#include "l3_canonical_coordinate_decode.hpp"
#include "l3_canonical_direct_endpoint_scope.hpp"
#include "l3_canonical_seed_screen_reduce.hpp"
#include <atomic>
#include <functional>

namespace rgsml::app::l3_automatch::canonical {
// Only a pure MBEQ hypothesis is repairable here. Existing user filters,
// unrelated DSPs, module ordering and identity are never modified.
[[nodiscard]] inline std::optional<CoordinateInventory> mbeq_residual_anchor(
    const Baseline& base,const CandidateDraft& parent,std::int64_t sample_rate,
    const SeedPermissions& permissions,const std::array<bool,4>& domains) {
    if(!domains[0]||!direct_endpoint_candidate_permitted(base,parent,permissions,domains))return {};
    std::vector<CoordinateRequest> requests;
    const auto append=[&](dsp::ModuleInstanceId instance,const dsp::MultiBandEqParameters& eq,std::size_t first){
        for(std::size_t k=first;k<eq.bands().size();++k){
            const auto& b=eq.bands()[k];
            if(!b.enabled()||b.routing()!=dsp::EqRouting::STEREO||
               b.filter_type()!=dsp::EqFilterType::BELL)return false;
            requests.push_back({Slot::peq,instance,m09_frozen::NativeField::gain_db,b.band_id(),{},{}});
        }
        return !requests.empty();
    };
    if(parent.chain.instances().size()>base.chain.instances().size()){
        const auto adds=reconstruct_ordinary_additions(base.registry,base.chain,base.bindings,parent.chain,parent.bindings);
        if(!adds||adds->size()!=1U||adds->front().type!=multiband_eq_type)return {};
        const auto* eq=std::get_if<dsp::MultiBandEqParameters>(&adds->front().parameters);
        if(!eq||!append(adds->front().instance,*eq,0U))return {};
    }else{
        const auto delta=draft_delta(base,parent);
        if(!delta||delta->size()!=1U)return {};
        const auto& change=delta->front();
        const auto* before=std::get_if<dsp::MultiBandEqParameters>(&change.before);
        const auto* after=std::get_if<dsp::MultiBandEqParameters>(&change.after);
        if(!before||!after||!valid_mbeq_reuse_delta(change.before,change.after,
            change.prior_bypass,change.next_bypass,base.native_mbeq==change.instance))return {};
        if(change.prior_bypass){
            for(const auto& b:after->bands()){
                const auto* bell=std::get_if<dsp::BellPayload>(&b.payload());
                if(bell&&bell->gain_db!=0.)
                    requests.push_back({Slot::peq,change.instance,m09_frozen::NativeField::gain_db,b.band_id(),{},{}});
            }
            if(requests.empty())return {};
        }else if(!append(change.instance,*after,before->bands().size()))return {};
    }
    return search_coordinates(base,parent,requests,sample_rate,permissions);
}
struct MbeqRepairProposal final {
    std::size_t parent_index{};
    double strength{};
    CandidateDraft draft;
    CoordinateInventory anchor;
};
[[nodiscard]] inline std::optional<MbeqRepairProposal> propose_mbeq_repair(
    const Baseline& base,const CandidateDraft& parent,const SeedScreenEntry& trial,
    std::int64_t sample_rate,const SeedPermissions& permissions,const std::array<bool,4>& domains,
    double fraction) {
    // Measured failed strict gate only; not an unavailable or successful
    // observation. No assumption that less gain guarantees admissibility.
    if(!trial.measured||trial.admissible||!trial.observation||!std::isfinite(fraction)||
       fraction<=0.0||fraction>=1.0)return {};
    const auto& obs=*trial.observation;
    if(!obs.native_population_current||!obs.raw_target||!std::isfinite(*obs.raw_target)||
       *obs.raw_target<0.0||(obs.peak_pass&&obs.protected_pass&&obs.stereo_pass))return {};
    const auto anchor=mbeq_residual_anchor(base,parent,sample_rate,permissions,domains);
    if(!anchor)return {};
    std::vector<double> values;
    for(const auto& item:anchor->bindings){
        const auto u=item.transform.to_normalized(item.initial_physical*fraction);
        if(!u)return {};
        values.push_back(*u);
    }
    auto draft=decode_coordinates(base,parent,*anchor,values);
    if(!draft||draft->candidate_identity==parent.candidate_identity||
       !direct_endpoint_candidate_permitted(base,*draft,permissions,domains))return {};
    const auto rebound=mbeq_residual_anchor(base,*draft,sample_rate,permissions,domains);
    if(!rebound||rebound->bindings.size()!=anchor->bindings.size())return {};
    return MbeqRepairProposal{trial.stream_index,fraction,std::move(*draft),*rebound};
}
// No repeated tuning of a fixed music pair. At most two lower-strength
// hypotheses from one measured rejected parent, deduplicated against all
// seed identities. Ranking the rejected parent only schedules a trial.
[[nodiscard]] inline std::optional<std::vector<MbeqRepairProposal>> plan_mbeq_repairs(
    const Baseline& base,const std::vector<SeedStreamEntry>& stream,const SeedScreenResult& screen,
    std::int64_t sample_rate,const SeedPermissions& permissions,const std::array<bool,4>& domains,
    std::size_t limit) {
    if(screen.cancelled||!limit||limit>2U)return {};
    std::vector<m10_frozen::ExactCacheBytes> seen;
    for(const auto& entry:stream)if(entry.candidate)seen.push_back(entry.candidate->candidate_identity);
    std::vector<std::size_t> attempted;
    std::vector<const SeedScreenEntry*> ranked;
    for(const auto& trial:screen.trials){
        if(trial.stream_index>=stream.size()||!stream[trial.stream_index].candidate||
           std::find(attempted.begin(),attempted.end(),trial.stream_index)!=attempted.end())return {};
        attempted.push_back(trial.stream_index);
        if(trial.measured&&!trial.admissible&&trial.observation&&trial.observation->raw_target&&
           std::isfinite(*trial.observation->raw_target)&&*trial.observation->raw_target>=0.0)ranked.push_back(&trial);
    }
    std::stable_sort(ranked.begin(),ranked.end(),[](auto a,auto b){
        return *a->observation->raw_target!=*b->observation->raw_target?
            *a->observation->raw_target<*b->observation->raw_target:a->stream_index<b->stream_index;
    });
    std::vector<MbeqRepairProposal> result;
    for(const auto* trial:ranked){
        for(double fraction:{0.5,0.25}){
            auto proposal=propose_mbeq_repair(base,*stream[trial->stream_index].candidate,*trial,
                sample_rate,permissions,domains,fraction);
            if(!proposal||std::find(seen.begin(),seen.end(),proposal->draft.candidate_identity)!=seen.end())continue;
            seen.push_back(proposal->draft.candidate_identity);
            result.push_back(std::move(*proposal));
            if(result.size()==limit)return result;
        }
        if(!result.empty())break;
    }
    return result;
}
struct MbeqRepairAttempt final {
    MbeqRepairProposal proposal;
    SeedScreenEntry trial;
};
struct MbeqRepairRound final {
    std::vector<MbeqRepairAttempt> attempts;
    std::optional<std::size_t> winner;
    std::optional<NativeDraftQualification> evidence;
    bool cancelled{};
};
// Same independent native evaluator and deterministic strict reducer.
// A rejected parent's measurement is never transplanted to a new graph.
template<class Evaluate>
[[nodiscard]] inline std::optional<MbeqRepairRound> evaluate_mbeq_repairs(
    const Baseline& base,const std::vector<SeedStreamEntry>& stream,const SeedScreenResult& screen,
    const m10_frozen::TargetCost& fixed,std::int64_t sample_rate,const SeedPermissions& permissions,
    const std::array<bool,4>& domains,std::size_t limit,Evaluate&& evaluate,
    const std::atomic<bool>* cancellation=nullptr) {
    if(!fixed.valid_measured()||screen.winner.has_value()!=screen.evidence.has_value())return {};
    if(screen.winner&&(*screen.winner>=stream.size()||!stream[*screen.winner].candidate||
       screen.evidence->candidate_identity!=stream[*screen.winner].candidate->candidate_identity||
       !screen.evidence->admissible_diagnostic()))return {};
    auto proposals=plan_mbeq_repairs(base,stream,screen,sample_rate,permissions,domains,limit);
    if(!proposals)return {};
    MbeqRepairRound out;
    SeedScreenResult reduced;reduced.evidence=screen.evidence;
    const auto stopped=[&]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    for(std::size_t i=0;i<proposals->size();++i){
        if(stopped()){out.cancelled=true;break;}
        auto& p=(*proposals)[i];
        const auto started=std::chrono::steady_clock::now();
        auto evidence=std::invoke(evaluate,p.draft);
        const auto elapsed=std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-started).count();
        SeedScreenEntry trial{i,false,false,{}, {},elapsed};
        if(!stopped()){
            reduce_seed_observation(reduced,p.draft,fixed,trial,std::move(evidence),elapsed);
            trial=std::move(reduced.trials.back());reduced.trials.pop_back();
        }
        out.attempts.push_back({std::move(p),std::move(trial)});
        if(stopped()){out.cancelled=true;break;}
    }
    if(stopped())out.cancelled=true;
    if(!out.cancelled&&reduced.winner){out.winner=reduced.winner;out.evidence=std::move(reduced.evidence);}
    return out;
}
} // namespace rgsml::app::l3_automatch::canonical
