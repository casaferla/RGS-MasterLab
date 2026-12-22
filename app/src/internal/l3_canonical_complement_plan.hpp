#pragma once
#include "l3_canonical_disjoint_seed_merge.hpp"
#include "l3_canonical_seed_screen_reduce.hpp"
#include <cmath>
#include <functional>

namespace rgsml::app::l3_automatch::canonical {
// A ranked set of NEW hypotheses. An isolated seed's measured advantage
// is a scheduling hint only; it is not the expected joint score.
struct ComplementProposal final {
    std::size_t parent_index{},complement_index{};
    double best_domain_advantage{};
    CandidateDraft draft;
    // Scheduling only: measured donor advantage in the weakest
    // requested domain(s) of the parent, not a joint predicted score.
    double weakest_domain_advantage{};
    double tonal_advantage{};
    bool tonal_transplant{};
    double stereo_advantage{};
    bool stereo_transplant{};
    std::optional<std::size_t> coexistence_stereo_donor;
};
// Keep strong Tonal donors in the composition pool, but prefer a
// measured Dynamics-preserving alternative within 75% of the strongest
// Tonal advantage. This is proposal order only, never a safety estimate.
[[nodiscard]] inline bool coexistence_tonal_precedes(double a_tonal,double b_tonal,
    double a_dynamics,double b_dynamics,double strongest) noexcept {
    const auto within_tonal_band=[strongest](double tonal){return tonal>=0.75*strongest;};
    if(within_tonal_band(a_tonal)!=within_tonal_band(b_tonal))return within_tonal_band(a_tonal);
    if(within_tonal_band(a_tonal)&&within_tonal_band(b_tonal)&&a_dynamics!=b_dynamics)return a_dynamics>b_dynamics;
    return a_tonal>b_tonal;
}
[[nodiscard]] inline std::optional<std::vector<ComplementProposal>> plan_seed_complements(
    const Baseline& baseline,const std::vector<SeedStreamEntry>& stream,
    const SeedScreenResult& screen,const SeedPermissions& permissions,
    const std::array<bool,4>& requested,std::size_t limit,
    const std::function<bool(const CandidateDraft&)>& admit={},bool weakest_first=false) {
    if(screen.cancelled||!limit||limit>3U||
       (limit==3U&&(!weakest_first||!requested[0]||!requested[2]))||!screen.winner||!screen.evidence||
       *screen.winner>=stream.size()||!stream[*screen.winner].candidate||
       !std::any_of(requested.begin(),requested.end(),[](bool v){return v;}))return {};
    const auto& parent=*stream[*screen.winner].candidate;
    if(screen.evidence->candidate_identity!=parent.candidate_identity||
       !screen.evidence->admissible_diagnostic()||!delta_permitted(baseline,parent,permissions))return {};
    const auto winner=std::find_if(screen.trials.begin(),screen.trials.end(),[&](const auto& t){
        return t.stream_index==*screen.winner;
    });
    if(winner==screen.trials.end()||!winner->measured||!winner->admissible||!winner->observation)return {};
    std::optional<double> weakest;
    for(std::size_t d=0;d<requested.size();++d){
        if(!requested[d])continue;
        const auto value=winner->observation->domain_proximity[d];
        if(!value||!std::isfinite(*value))return std::vector<ComplementProposal>{};
        if(!weakest||*value<*weakest)weakest=*value;
    }
    std::vector<ComplementProposal> proposals;
    std::vector<std::size_t> seen_indices;
    std::vector<m10_frozen::ExactCacheBytes> seen_graphs;
    for(const auto& item:stream)if(item.candidate)seen_graphs.push_back(item.candidate->candidate_identity);
    for(const auto& trial:screen.trials) {
        if(trial.stream_index>=stream.size()||!stream[trial.stream_index].candidate||
           std::find(seen_indices.begin(),seen_indices.end(),trial.stream_index)!=seen_indices.end())return {};
        seen_indices.push_back(trial.stream_index);
        if(trial.stream_index==*screen.winner||!trial.measured||!trial.admissible||
           !trial.observation||!trial.balanced_target||!std::isfinite(*trial.balanced_target))continue;
        // No missing-domain imputation and no score extrapolation.
        double advantage=0.0,weak_advantage=0.0;
        bool comparable=true;
        for(std::size_t d=0;d<requested.size();++d) {
            if(!requested[d])continue;
            const auto x=winner->observation->domain_proximity[d],y=trial.observation->domain_proximity[d];
            if(!x||!y||!std::isfinite(*x)||!std::isfinite(*y)){comparable=false;break;}
            advantage=(std::max)(advantage,*y-*x);
            if(weakest&&*x==*weakest)weak_advantage=(std::max)(weak_advantage,*y-*x);
        }
        if(!comparable||!std::isfinite(advantage)||advantage<=0.0)continue;
        auto merged=merge_disjoint_seed_drafts(baseline,parent,*stream[trial.stream_index].candidate,permissions);
        bool transplant=false;
        const double tonal_advantage=requested[0]?
            *trial.observation->domain_proximity[0]-*winner->observation->domain_proximity[0]:0.0;
        if(!merged&&weakest_first&&tonal_advantage>0.0){
            merged=merge_v2_tonal_transplant(baseline,parent,*stream[trial.stream_index].candidate,permissions,requested);
            transplant=merged.has_value();
        }
        const double stereo_advantage=requested[2]?
            *trial.observation->domain_proximity[2]-*winner->observation->domain_proximity[2]:0.0;
        bool stereo_transplant=false;
        if(!merged&&weakest_first&&stereo_advantage>0.0){
            merged=merge_v2_stereo_transplant(baseline,parent,*stream[trial.stream_index].candidate,permissions,requested);
            stereo_transplant=merged.has_value();
        }
        if(!merged||std::find(seen_graphs.begin(),seen_graphs.end(),merged->candidate_identity)!=seen_graphs.end()||
           (admit&&!admit(*merged)))continue;
        // V2 defers deduplication between hypotheses until after ranking:
        // a compensated and an uncompensated donor can yield the same graph.
        // Do not discard the better measured donor just because it ran later.
        if(!weakest_first)seen_graphs.push_back(merged->candidate_identity);
        proposals.push_back({*screen.winner,trial.stream_index,advantage,std::move(*merged),weak_advantage,tonal_advantage,transplant,stereo_advantage,stereo_transplant});
    }
    std::stable_sort(proposals.begin(),proposals.end(),[weakest_first](const auto& a,const auto& b){
        if(weakest_first&&a.weakest_domain_advantage!=b.weakest_domain_advantage)
            return a.weakest_domain_advantage>b.weakest_domain_advantage;
        if(a.best_domain_advantage!=b.best_domain_advantage)return a.best_domain_advantage>b.best_domain_advantage;
        return a.complement_index<b.complement_index;
    });
    if(weakest_first){
        std::vector<m10_frozen::ExactCacheBytes> ranked_graphs;
        proposals.erase(std::remove_if(proposals.begin(),proposals.end(),[&](const auto& item){
            const auto& identity=item.draft.candidate_identity;
            if(std::find(ranked_graphs.begin(),ranked_graphs.end(),identity)!=ranked_graphs.end())return true;
            ranked_graphs.push_back(identity);
            return false;
        }),proposals.end());
    }
    // In V2 reserve the second complement for a genuine Tonal donor
    // when it is positive and distinct. Retain the usual weakest-domain
    // first choice. Budget, measured admission and ranking stay intact.
    if(weakest_first&&requested[0]&&limit>=2U&&proposals.size()>1U){
        const auto best=std::max_element(proposals.begin(),proposals.end(),[](const auto& a,const auto& b){
            return a.tonal_advantage<b.tonal_advantage;
        });
        if(best!=proposals.begin()&&best->tonal_advantage>0.0)
            std::rotate(proposals.begin()+1,best,best+1);
        else if(best==proposals.begin()&&best->tonal_advantage>0.0&&requested[2]){
            // A second Tonal-only variant is less informative than an
            // independently measured Stereo improvement when both fit.
            const auto side=std::max_element(proposals.begin()+1,proposals.end(),[](const auto& a,const auto& b){
                return a.stereo_advantage<b.stereo_advantage;
            });
            if(side->stereo_advantage>0.0)std::rotate(proposals.begin()+1,side,side+1);
        }
    }
    // Keep the two existing alternatives. The optional third hypothesis
    // uses TWO independently measured positive domain advantages on the
    // same seed parent, not a sum of the donors' observed costs.
    std::optional<ComplementProposal> coexistence;
    if(limit==3U){
        std::vector<const ComplementProposal*> tonal,side;
        for(const auto& item:proposals){
            if(item.tonal_advantage>0.0)tonal.push_back(&item);
            if(item.stereo_advantage>0.0)side.push_back(&item);
        }
        std::stable_sort(tonal.begin(),tonal.end(),[](auto a,auto b){return a->tonal_advantage>b->tonal_advantage;});
        if(requested[1]&&!tonal.empty()){
            const auto strongest=tonal.front()->tonal_advantage;
            const auto dynamics=[&](const ComplementProposal* item){
                const auto row=std::find_if(screen.trials.begin(),screen.trials.end(),[&](const auto& t){
                    return t.stream_index==item->complement_index;
                });
                return row!=screen.trials.end()&&row->observation?
                    row->observation->domain_proximity[1]:std::optional<double>{};
            };
            // All ranked proposals previously passed finite requested
            // domain checks. Do not rank missing measurements as zero.
            if(std::all_of(tonal.begin(),tonal.end(),[&](const auto* item){
                const auto x=dynamics(item);return x&&std::isfinite(*x);
            }))std::stable_sort(tonal.begin(),tonal.end(),[&](auto a,auto b){
                return coexistence_tonal_precedes(a->tonal_advantage,b->tonal_advantage,
                    *dynamics(a),*dynamics(b),strongest);
            });
        }
        std::stable_sort(side.begin(),side.end(),[](auto a,auto b){return a->stereo_advantage>b->stereo_advantage;});
        for(const auto* t:tonal){
            for(const auto* s:side){
                if(t->complement_index==s->complement_index)continue;
                auto joint=merge_v2_spectral_coexistence(baseline,parent,*stream[t->complement_index].candidate,
                    *stream[s->complement_index].candidate,permissions,requested);
                if(!joint||std::find(seen_graphs.begin(),seen_graphs.end(),joint->candidate_identity)!=seen_graphs.end()||
                   std::any_of(proposals.begin(),proposals.end(),[&](const auto& p){return p.draft.candidate_identity==joint->candidate_identity;})||
                   (admit&&!admit(*joint)))continue;
                coexistence=ComplementProposal{*screen.winner,t->complement_index,
                    (std::max)(t->best_domain_advantage,s->best_domain_advantage),std::move(*joint),
                    (std::max)(t->weakest_domain_advantage,s->weakest_domain_advantage),
                    t->tonal_advantage,true,s->stereo_advantage,true,s->complement_index};
                break;
            }
            if(coexistence)break;
        }
    }
    const auto single_limit=(std::min)(limit,std::size_t{2U});
    if(proposals.size()>single_limit)
        proposals.erase(proposals.begin()+static_cast<std::ptrdiff_t>(single_limit),proposals.end());
    if(coexistence)proposals.push_back(std::move(*coexistence));
    return proposals;
}
} // namespace rgsml::app::l3_automatch::canonical
