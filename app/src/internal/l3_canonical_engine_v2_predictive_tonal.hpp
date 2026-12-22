#pragma once
#include "l3_canonical_m20_tonal_prediction.hpp"
#include "l3_canonical_global_tonal_seed.hpp"
#include "l3_canonical_host_seed_output.hpp"
#include "l3_canonical_direct_endpoint_scope.hpp"
#include "l3_canonical_coordinate_decode.hpp"
#include "l3_canonical_engine_v2_retained_pairs.hpp"
#include "l3_canonical_engine_v2_band_growth.hpp"
#include "l3_canonical_engine_v2_frequency.hpp"
#include "l3_canonical_m19_predictive_gain.hpp"
#include "l3_m10_original_definition_authority.hpp"

namespace rgsml::app::l3_automatch::canonical {
// Predict the incremental stereo transfer, preserving unchanged routes.
// This is an LTI approximation on Fixed, never a statement about
// downstream nonlinear stages or a qualification result.
struct PredictableTonalEffect final {
    std::optional<dsp::ParametricEqParameters> next,prior;
    std::vector<core::Uuid> tunable_bands;
};
[[nodiscard]] inline std::optional<PredictableTonalEffect> v2_predictable_tonal_effect(
    const Baseline& baseline,const CandidateDraft& draft) {
    std::vector<dsp::EqBandParameters> next,prior;
    std::vector<core::Uuid> tunable;
    const auto linear=[](const auto& band){
        return band.routing()==dsp::EqRouting::STEREO&&
            (std::get_if<dsp::BellPayload>(&band.payload())||std::get_if<dsp::ShelfPayload>(&band.payload()));
    };
    const auto append=[&](const dsp::ParametricEqParameters& eq,const dsp::ParametricEqParameters* previous){
        for(const auto& band:eq.bands()){
            if(previous&&std::find(previous->bands().begin(),previous->bands().end(),band)!=previous->bands().end()){
                if(band.enabled()&&linear(band))tunable.push_back(band.band_id());
                continue;
            }
            if(!band.enabled())continue;
            if(!linear(band))return false;
            next.push_back(band);tunable.push_back(band.band_id());
        }
        if(previous)for(const auto& band:previous->bands()){
            if(std::find(eq.bands().begin(),eq.bands().end(),band)!=eq.bands().end()||!band.enabled())continue;
            if(!linear(band))return false;
            prior.push_back(band);
        }
        return true;
    };
    if(draft.chain.instances().size()>baseline.chain.instances().size()){
        const auto adds=reconstruct_ordinary_additions(baseline.registry,baseline.chain,baseline.bindings,draft.chain,draft.bindings);
        if(!adds||adds->size()!=1U||slot_for_type(adds->front().type)!=Slot::peq)return {};
        const auto* eq=std::get_if<dsp::ParametricEqParameters>(&adds->front().parameters);
        if(!eq||!append(*eq,nullptr))return {};
    }else{
        const auto delta=draft_delta(baseline,draft);
        if(!delta||delta->size()!=1U||delta->front().slot!=Slot::peq||delta->front().next_bypass)return {};
        const auto& edit=delta->front();
        const auto* eq=std::get_if<dsp::ParametricEqParameters>(&edit.after);
        const auto* old=std::get_if<dsp::ParametricEqParameters>(&edit.before);
        if(!eq||!old||!append(*eq,edit.prior_bypass?nullptr:old))return {};
    }
    if(next.empty()&&prior.empty())return {};
    PredictableTonalEffect out;
    if(!next.empty()){
        const auto p=dsp::ParametricEqParameters::create(std::move(next));
        if(!p)return {};
        out.next=*p.value();
    }
    if(!prior.empty()){
        const auto p=dsp::ParametricEqParameters::create(std::move(prior));
        if(!p)return {};
        out.prior=*p.value();
    }
    out.tunable_bands=std::move(tunable);
    return out;
}

// Recover every legal Tonal prefix from the measured native bank before
// V1-style mixed scheduling can truncate it. Reuse the allocated IDs,
// do not reallocate bands or fabricate frequency authority.
[[nodiscard]] inline std::optional<MixedOrdinarySeedStream> v2_full_tonal_bank_pool(
    const EngineSeedRequest& request,const m09_frozen::NativeFamilySeedBank& bank,
    std::span<const V2FrequencyAuthority> authority,const std::atomic<bool>* cancellation=nullptr) {
    MixedOrdinarySeedStream pool;
    if(request.corrective[0])pool.global_tonal_dictionary=bank.global_tonal_dictionary;
    if(!request.corrective[0]||!request.permissions.allow_existing_band_addition)return pool;
    const auto stopped=[&]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    for(const auto& prefix:bank.tonal){
        if(stopped())return {};
        std::vector<V2BandProposal> proposals;
        for(const auto& band:prefix.payload.bands())if(band.enabled()&&band.routing()==dsp::EqRouting::STEREO)
            proposals.emplace_back(band);
        if(proposals.empty()||proposals.size()!=prefix.payload.bands().size())continue;
        for(const auto& node:request.baseline.chain.instances()){
            if(stopped())return {};
            if(pool.entries.size()>=request.budget.seed_attempts)break;
            if(!node.active()||slot_for_type(node.module_type_id())!=Slot::peq)continue;
            const auto draft=build_v2_band_growth_seed(request,node.instance_id(),proposals);
            if(!draft||std::any_of(pool.entries.begin(),pool.entries.end(),[&](const auto& entry){
                return entry.candidate->candidate_identity==draft->entry.candidate->candidate_identity;
            }))continue;
            pool.entries.push_back(draft->entry);pool.anchors.push_back(draft->anchor);++pool.existing;
        }
    }
    if(!extend_v2_shape_inventories(request,pool,cancellation)||
       !extend_v2_frequency_inventories(request,pool,authority,cancellation))return {};
    return pool;
}

// A global candidate reuses a Product-allocated ordinary PEQ instance
// from a scheduled pure Tonal addition, or grows an existing active
// PEQ within its remaining capacity. Never manufacture an owner ID.
[[nodiscard]] inline std::optional<AnchoredOrdinarySeed> v2_global_tonal_candidate(
    const EngineSeedRequest& request,const MixedOrdinarySeedStream& stream,
    const m11_frozen::NativeFixedPopulation& fixed,const m08_frozen::AmountConfig& amount,
    std::span<const m09_frozen::NativeEqAtom> dictionary,const std::atomic<bool>* cancellation) {
    if(dictionary.empty()||!request.corrective[0])return {};
    const auto& base=request.baseline;
    const auto allowed=direct_endpoint_permissions(request.permissions,request.corrective);
    if(request.permissions.allow_ordinary_additions){
        const auto ids=seed_protected_ids(base,request.project_ids);
        if(!ids)return {};
        for(const auto& item:stream.entries){
            if(cancellation&&cancellation->load(std::memory_order_acquire))return {};
            if(!item.candidate||item.candidate->chain.instances().size()!=base.chain.instances().size()+1U)continue;
            const auto effect=v2_predictable_tonal_effect(base,*item.candidate);
            if(!effect)continue;
            auto adds=reconstruct_ordinary_additions(base.registry,base.chain,base.bindings,
                item.candidate->chain,item.candidate->bindings);
            if(!adds||adds->size()!=1U||slot_for_type(adds->front().type)!=Slot::peq)continue;
            const auto eq=fit_global_tonal_seed(fixed,amount,dictionary,6U,cancellation);
            if(!eq)break;
            adds->front().parameters=*eq;
            const auto staged=stage_ordinary_additions(base.registry,base.chain,base.bindings,*adds,*ids);
            if(!staged)break;
            CandidateDraft draft{staged->registry,staged->chain,staged->bindings,
                staged->before_identity,staged->after_identity};
            if(!direct_endpoint_candidate_permitted(base,draft,allowed,request.corrective))break;
            const auto anchor=ordinary_addition_inventory(base,draft,request.sample_rate,allowed,
                request.corrective,request.p2_policy);
            if(anchor)return AnchoredOrdinarySeed{{{},SeedDisposition::ready,draft},*anchor};
            break;
        }
    }
    if(!request.permissions.allow_existing_band_addition)return {};
    const auto nodes=base.chain.instances();
    for(std::size_t i=0;i<nodes.size();++i){
        if(cancellation&&cancellation->load(std::memory_order_acquire))return {};
        if(!nodes[i].active()||slot_for_type(nodes[i].module_type_id())!=Slot::peq)continue;
        const auto* old=std::get_if<dsp::ParametricEqParameters>(&base.bindings[i].parameters);
        if(!old||old->bands().size()>=6U)continue;
        const auto eq=fit_global_tonal_seed(fixed,amount,dictionary,6U-old->bands().size(),cancellation);
        if(!eq)continue;
        std::vector<V2BandProposal> proposals;
        for(const auto& band:eq->bands())proposals.emplace_back(band);
        const auto seed=build_v2_band_growth_seed(request,nodes[i].instance_id(),proposals);
        if(seed)return seed;
    }
    return {};
}

// Exactly one alternate, drawn from the existing legal PEQ hypotheses
// or the new conservative global fit.
// Preserve the best original proxy parent and every non-PEQ family;
// if full, spend a slot belonging to another pure PEQ hypothesis.
// The proxy does not decide the measured winner.
[[nodiscard]] inline bool insert_v2_predictive_tonal_seed(
    const EngineSeedRequest& request,MixedOrdinarySeedStream& stream,
    const m11_frozen::NativeFixedPopulation& fixed,const m08_frozen::AmountConfig& amount,
    const std::atomic<bool>* cancellation=nullptr,
    const MixedOrdinarySeedStream* bank_pool=nullptr,std::size_t native_prefixes=0U) {
    if(!valid_host_seed_output(request,stream)||
       (bank_pool&&!valid_host_seed_output(request,*bank_pool)))return false;
    const auto stopped=[&]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    if(stopped())return false;
    auto& audit=stream.predictive_audit;
    audit.native_prefixes=native_prefixes;
    audit.bank_proposals=bank_pool?bank_pool->entries.size():0U;
    if(!request.corrective[0])return true;
    audit.state=PredictiveTonalState::missing_authority;
    if(!fixed.measured_fixed_tonal_spectrum||
       !fixed.original_definition_authority||fixed.exact_definition_authority_content.empty()||
       m10_frozen::exact_original_native_definition_content(*fixed.original_definition_authority)!=fixed.exact_definition_authority_content)return true;
    const auto& source=*fixed.measured_fixed_tonal_spectrum;
    const auto& definitions=*fixed.original_definition_authority;
    if(source.sample_rate_hz!=request.sample_rate)return true;
    const auto& grid=definitions.t01.authoritative_primary_grid;
    const auto common=definitions.t02_t06.exact_common;
    const auto floor=definitions.t02_t06.exact_accepted_density_floor;
    const auto zero=predict_m20_tonal(source,common,floor,grid);
    audit.state=PredictiveTonalState::unavailable_zero;
    if(!zero)return true;
    const auto target=tonal_prediction_targets(fixed,amount,*zero);
    audit.state=PredictiveTonalState::unavailable_targets;
    if(!target)return true;
    const auto zero_loss=predictive_tonal_loss(*target,*zero);
    if(!zero_loss)return true;
    audit.zero_loss=zero_loss;
    struct Scored final {const MixedOrdinarySeedStream* source;std::size_t index;double loss;};
    std::vector<Scored> eligible;
    const auto predict=[&](const CandidateDraft& draft){
        const auto eq=v2_predictable_tonal_effect(request.baseline,draft);
        return eq?predict_m20_tonal(source,common,floor,grid,
            eq->next?&*eq->next:nullptr,eq->prior?&*eq->prior:nullptr):std::nullopt;
    };
    MixedOrdinarySeedStream global_pool;
    if(bank_pool){
        const auto global=v2_global_tonal_candidate(request,stream,fixed,amount,
            bank_pool->global_tonal_dictionary,cancellation);
        if(global&&global->entry.candidate){
            audit.global_ready=true;
            global_pool.entries.push_back(global->entry);
            global_pool.anchors.push_back(global->anchor);
            if(global->entry.candidate->chain.instances().size()>request.baseline.chain.instances().size())
                global_pool.additive=1U;
            else global_pool.existing=1U;
        }
    }
    if(stopped())return false;
    for(const auto* pool:std::array<const MixedOrdinarySeedStream*,3>{&stream,bank_pool,&global_pool}){
        if(!pool)continue;
        for(std::size_t i=0;i<pool->entries.size();++i){
            if(stopped())return false;
            const auto& candidate=*pool->entries[i].candidate;
            if(std::any_of(eligible.begin(),eligible.end(),[&](const auto& e){
                return e.source->entries[e.index].candidate->candidate_identity==candidate.candidate_identity;
            }))continue;
            const auto p=predict(candidate);
            if(!p)continue;
            const auto loss=predictive_tonal_loss(*target,*p);
            if(loss)eligible.push_back({pool,i,*loss});
        }
    }
    audit.scored=eligible.size();
    audit.state=PredictiveTonalState::no_scored_seed;
    if(eligible.empty())return true;
    std::stable_sort(eligible.begin(),eligible.end(),[](const auto& a,const auto& b){return a.loss<b.loss;});
    // Prefer a distinct, already improving bank hypothesis if one
    // exists. Otherwise refine the best scheduled seed. This prevents
    // a local minimum of a scheduled parent from starving exploration.
    const auto novel_bank=std::find_if(eligible.begin(),eligible.end(),[&](const auto& candidate){
        return candidate.source!=&stream&&candidate.loss+1e-9<*zero_loss;
    });
    const auto global_parent=std::find_if(eligible.begin(),eligible.end(),[&](const auto& candidate){
        return candidate.source==&global_pool&&candidate.loss+1e-9<*zero_loss;
    });
    const auto& parent=global_parent!=eligible.end()?*global_parent:
        novel_bank!=eligible.end()?*novel_bank:eligible.front();
    const auto& seed=*parent.source->entries[parent.index].candidate;
    const auto& anchor=parent.source->anchors[parent.index];
    const auto effect=v2_predictable_tonal_effect(request.baseline,seed);
    if(!effect)return true;
    std::vector<double> values;
    for(const auto& c:anchor.bindings)values.push_back(c.initial_u);
    double best=parent.loss;
    audit.parent_loss=best;
    auto selected=seed;
    // Bounded gain, frequency and shape sweeps, exclusively on the
    // previously authenticated coordinates. No new render allowance.
    using F=m09_frozen::NativeField;
    // D2 already fitted every band jointly with a low-frequency proposal
    // constraint. Do not undo that conservative seed before native measurement.
    if(parent.source!=&global_pool)for(double step:{1.0,0.5}){
        for(std::size_t i=0;i<anchor.bindings.size();++i){
            if(stopped())return false;
            const auto& c=anchor.bindings[i];
            if(c.request.slot!=Slot::peq||!c.request.band||
               std::find(effect->tunable_bands.begin(),effect->tunable_bands.end(),*c.request.band)==effect->tunable_bands.end())continue;
            const auto field=c.request.field;
            if(field!=F::gain_db&&field!=F::frequency_hz&&field!=F::q&&field!=F::shelf_slope)continue;
            const auto prior=c.transform.from_normalized(values[i]);
            if(!prior||(field==F::gain_db&&std::abs(*prior)>3.0))continue;
            auto next_values=values;
            auto next_selected=selected;
            auto next_best=best;
            for(double sign:{-1.0,1.0}){
                double physical=*prior;
                if(field==F::gain_db)physical=std::clamp(*prior+sign*step,-3.0,3.0);
                else if(field==F::frequency_hz)physical=*prior*std::exp2(sign*step/6.0);
                else physical=*prior*std::exp2(sign*step/4.0);
                if(physical==*prior||!std::isfinite(physical))continue;
                const auto u=c.transform.to_normalized(physical);
                if(!u)continue;
                auto trial_values=values;trial_values[i]=*u;
                const auto trial=decode_coordinates(request.baseline,seed,anchor,trial_values);
                if(!trial)continue;
                ++audit.decoded;
                const auto p=predict(*trial);
                if(!p)continue;
                const auto loss=predictive_tonal_loss(*target,*p);
                if(loss&&*loss+1e-9<next_best){
                    ++audit.improved;
                    next_best=*loss;next_selected=*trial;next_values=std::move(trial_values);
                }
            }
            best=next_best;selected=std::move(next_selected);values=std::move(next_values);
        }
    }
    if(stopped())return false;
    const auto already_scheduled=[&](const CandidateDraft& draft){
        return std::any_of(stream.entries.begin(),stream.entries.end(),[&](const auto& entry){
            return entry.candidate->candidate_identity==draft.candidate_identity;
        });
    };
    if(already_scheduled(selected)&&parent.source!=&stream){
        selected=seed;best=parent.loss;
    }
    audit.best_loss=best;
    audit.state=PredictiveTonalState::no_proxy_improvement;
    if(!(best+1e-9<*zero_loss))return true;
    audit.state=PredictiveTonalState::duplicate;
    if(already_scheduled(selected))return true;
    audit.state=PredictiveTonalState::invalid_candidate;
    const auto p=predict(selected);
    if(!p)return true;
    const auto energy=10.0*std::log10(p->common_energy/zero->common_energy);
    if(!std::isfinite(energy)||!direct_endpoint_candidate_permitted(request.baseline,selected,request.permissions,request.corrective))return true;
    std::vector<CoordinateRequest> requests;
    for(const auto& c:anchor.bindings)requests.push_back(c.request);
    const auto rebound=search_coordinates(request.baseline,selected,requests,request.sample_rate,request.permissions);
    if(!rebound)return true;
    auto entry=parent.source->entries[parent.index];entry.candidate=std::move(selected);
    const auto additive=[&](const SeedStreamEntry& e){return e.candidate->chain.instances().size()>request.baseline.chain.instances().size();};
    std::size_t index=stream.entries.size();
    if(index>=request.budget.seed_attempts){
        audit.state=PredictiveTonalState::no_budget_slot;
        // Prefer a redundant pure Tonal hypothesis, retaining the best
        // original parent whenever possible. Otherwise replace only a
        // duplicate pure Input Gain hypothesis, never a unique family.
        const auto best_scheduled=std::find_if(eligible.begin(),eligible.end(),[&](const auto& candidate){
            return candidate.source==&stream;
        });
        for(auto it=eligible.rbegin();it!=eligible.rend();++it){
            if(it->source!=&stream)continue;
            if(parent.source==&stream&&it->index==parent.index)continue;
            if(parent.source==&global_pool&&best_scheduled!=eligible.end()&&it->index==best_scheduled->index)continue;
            index=it->index;break;
        }
        if(index==stream.entries.size()){
            std::vector<std::size_t> pure_gain;
            for(std::size_t i=0;i<stream.entries.size();++i){
                const auto changes=draft_delta(request.baseline,*stream.entries[i].candidate);
                if(changes&&changes->size()==1U&&changes->front().slot==Slot::input_gain)pure_gain.push_back(i);
            }
            if(pure_gain.size()>1U)index=pure_gain.back();
        }
        if(index==stream.entries.size())return true;
    }
    if(index==stream.entries.size()){
        if(additive(entry))++stream.additive;else ++stream.existing;
        stream.entries.push_back(std::move(entry));stream.anchors.push_back(*rebound);
    }else{
        if(additive(stream.entries[index]))--stream.additive;else --stream.existing;
        if(additive(entry))++stream.additive;else ++stream.existing;
        stream.entries[index]=std::move(entry);stream.anchors[index]=*rebound;
    }
    stream.predictive_tonal=PredictiveTonalWitness{index,*zero_loss,best,energy};
    audit.global_inserted=parent.source==&global_pool;
    audit.state=PredictiveTonalState::inserted;
    return valid_host_seed_output(request,stream);
}
// A conservative Tonal hypothesis moves the changed gains toward
// their actual Fixed values, NOT toward zero for an existing active band.
// Newly introduced bands have zero audible gain at the neutral endpoint.
// Retain shape, identity and authorization; this is not a safety pass.
[[nodiscard]] inline std::optional<CandidateDraft> v2_backoff_tonal_gain(
    const EngineSeedRequest& request,const CandidateDraft& center,
    const CoordinateInventory& anchor,double fraction) {
    if(!std::isfinite(fraction)||fraction<=0.0||fraction>=1.0)return {};
    const auto effect=v2_predictable_tonal_effect(request.baseline,center);
    if(!effect)return {};
    using F=m09_frozen::NativeField;
    std::vector<double> values;
    bool changed=false;
    for(const auto& item:anchor.bindings){
        values.push_back(item.initial_u);
        const auto& req=item.request;
        if(req.slot!=Slot::peq||req.field!=F::gain_db||!req.band||
           std::find(effect->tunable_bands.begin(),effect->tunable_bands.end(),*req.band)==effect->tunable_bands.end())continue;
        double neutral=0.0;
        const auto& base=request.baseline;
        for(std::size_t k=0;k<base.bindings.size();++k){
            if(base.bindings[k].instance_id!=req.instance||!base.chain.instances()[k].active())continue;
            const auto* eq=std::get_if<dsp::ParametricEqParameters>(&base.bindings[k].parameters);
            if(!eq)return {};
            const auto band=std::find_if(eq->bands().begin(),eq->bands().end(),[&](const auto& b){return b.band_id()==*req.band;});
            if(band!=eq->bands().end()&&band->enabled()){
                const auto old=m09_frozen::read_native_physical_field(base.bindings[k].parameters,F::gain_db,req.band);
                if(!old)return {};
                neutral=*old;
            }
        }
        const auto physical=neutral+fraction*(item.initial_physical-neutral);
        if(physical==item.initial_physical)continue;
        const auto u=item.transform.to_normalized(physical);
        if(!u)return {};
        values.back()=*u;changed=true;
    }
    if(!changed)return {};
    const auto trial=decode_coordinates(request.baseline,center,anchor,values);
    if(!trial||trial->candidate_identity==center.candidate_identity||
       !direct_endpoint_candidate_permitted(request.baseline,*trial,request.permissions,request.corrective))return {};
    return trial;
}

// A second independent alternative only for Joint with Loudness
// authority. Keep the untrimmed PEQ candidate and at least one original
// pure gain hypothesis; never expand the measured seed budget.
[[nodiscard]] inline bool insert_v2_m19_compensated_tonal_seed(
    const EngineSeedRequest& request,MixedOrdinarySeedStream& stream,
    const m11_frozen::NativeFixedPopulation& fixed,const m08_frozen::AmountConfig& amount,
    const std::atomic<bool>* cancellation=nullptr) {
    if(!valid_host_seed_output(request,stream))return false;
    const auto stopped=[&]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    if(stopped())return false;
    if(!stream.predictive_tonal||!request.corrective[0]||!request.corrective[3]||
       !request.permissions.allow_payload_change[0])return true;
    auto& witness=*stream.predictive_tonal;
    if(witness.stream_index>=stream.entries.size())return false;
    const auto& base=request.baseline;
    const auto& tonal=*stream.entries[witness.stream_index].candidate;
    if(tonal.chain.instances().size()!=base.chain.instances().size()||
       !base.inventory.positions[0]||!base.chain.instances()[*base.inventory.positions[0]].active())return true;
    const auto trim=m19_predictive_gain_trim(fixed,amount,request.corrective,
        request.independent_ceiling,witness.estimated_energy_change_db);
    if(!trim||std::abs(*trim)<0.05)return true;
    const auto edit=canonical_gain_seed(base,*trim,GainDestination::input_gain,request.permissions);
    if(!edit)return true;
    const auto gain=draft(base,std::span<const SlotEdit>{&*edit,1});
    if(!gain)return true;
    const auto pair=build_v2_retained_pair(request,tonal,*gain);
    if(!pair)return true;
    const auto& candidate=*pair->entry.candidate;
    if(std::any_of(stream.entries.begin(),stream.entries.end(),[&](const auto& entry){
        return entry.candidate->candidate_identity==candidate.candidate_identity;
    }))return true;
    std::vector<CoordinateRequest> coordinates;
    for(const auto& item:stream.anchors[witness.stream_index].bindings)coordinates.push_back(item.request);
    for(const auto& item:pair->anchor.bindings){
        if(item.request.slot!=Slot::input_gain)continue;
        if(std::none_of(coordinates.begin(),coordinates.end(),[&](const auto& prior){return same_coordinate(prior,item.request);}))
            coordinates.push_back(item.request);
    }
    const auto anchor=search_coordinates(base,candidate,coordinates,request.sample_rate,request.permissions);
    if(!anchor)return true;
    std::vector<std::size_t> pure_gain;
    for(std::size_t i=0;i<stream.entries.size();++i){
        if(stopped())return false;
        const auto delta=draft_delta(base,*stream.entries[i].candidate);
        if(delta&&delta->size()==1U&&delta->front().slot==Slot::input_gain)pure_gain.push_back(i);
    }
    if(stopped())return false;
    std::size_t index=stream.entries.size();
    if(index<request.budget.seed_attempts){
        stream.entries.push_back(pair->entry);stream.anchors.push_back(*anchor);++stream.existing;
    }else{
        if(pure_gain.size()<2U)return true;
        index=pure_gain.back();
        stream.entries[index]=pair->entry;stream.anchors[index]=*anchor;
    }
    witness.compensated_stream_index=index;witness.compensation_gain_db=*trim;
    return valid_host_seed_output(request,stream);
}
// Keep the full predicted candidate and its M19 alternative. Spend at
// most one existing seed slot on a smaller correction with independent
// measurement, retaining one original pure gain and one pure EQ seed.
[[nodiscard]] inline bool insert_v2_backoff_tonal_seed(
    const EngineSeedRequest& request,MixedOrdinarySeedStream& stream,
    const std::atomic<bool>* cancellation=nullptr,
    const m11_frozen::NativeFixedPopulation* fixed=nullptr,
    const m08_frozen::AmountConfig* amount=nullptr) {
    if(!valid_host_seed_output(request,stream))return false;
    const auto stopped=[&]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    if(stopped())return false;
    if(!stream.predictive_tonal)return true;
    auto& witness=*stream.predictive_tonal;
    if(witness.stream_index>=stream.entries.size())return false;
    const auto& base=request.baseline;
    const auto& parent=*stream.entries[witness.stream_index].candidate;
    const auto& center=stream.anchors[witness.stream_index];
    double fraction=0.5;
    auto trial=v2_backoff_tonal_gain(request,parent,center,fraction);
    const auto novel=[&](const CandidateDraft& draft){
        return std::none_of(stream.entries.begin(),stream.entries.end(),[&](const auto& entry){
            return entry.candidate->candidate_identity==draft.candidate_identity;
        });
    };
    // Select one measured alternative from three cheap spectral
    // projections. Prefer no predicted excess; break ties by Tonal
    // loss. When all violate the proxy, minimize the worst excursion.
    // The full-strength candidate remains independently scheduled.
    if(fixed&&amount&&fixed->measured_fixed_tonal_spectrum&&fixed->original_definition_authority&&
       !fixed->exact_definition_authority_content.empty()&&
       m10_frozen::exact_original_native_definition_content(*fixed->original_definition_authority)==fixed->exact_definition_authority_content){
        const auto& source=*fixed->measured_fixed_tonal_spectrum;
        const auto& definitions=*fixed->original_definition_authority;
        const auto& grid=definitions.t01.authoritative_primary_grid;
        const auto common=definitions.t02_t06.exact_common;
        const auto floor=definitions.t02_t06.exact_accepted_density_floor;
        const auto zero=predict_m20_tonal(source,common,floor,grid);
        const auto targets=zero?tonal_prediction_targets(*fixed,*amount,*zero):std::nullopt;
        const auto zero_loss=targets?predictive_tonal_loss(*targets,*zero):std::nullopt;
        if(targets&&zero_loss){
            std::optional<double> best_excess,best_loss;
            for(const double factor:{0.5,0.25,0.75}){
                if(stopped())return false;
                const auto draft=v2_backoff_tonal_gain(request,parent,center,factor);
                if(!draft||!novel(*draft))continue;
                const auto effect=v2_predictable_tonal_effect(base,*draft);
                if(!effect)continue;
                const auto projected=predict_m20_tonal(source,common,floor,grid,
                    effect->next?&*effect->next:nullptr,effect->prior?&*effect->prior:nullptr);
                if(!projected)continue;
                const auto loss=predictive_tonal_loss(*targets,*projected);
                const auto excess=predictive_tonal_max_guard_excess(*targets,*projected);
                if(!loss||!excess||*loss>=*zero_loss)continue;
                if(!best_excess||*excess+1e-9<*best_excess||
                   (std::abs(*excess-*best_excess)<=1e-9&&*loss+1e-9<*best_loss)){
                    best_excess=*excess;best_loss=*loss;fraction=factor;trial=*draft;
                }
            }
        }
    }
    if(!trial||!novel(*trial))return true;
    std::vector<CoordinateRequest> coordinates;
    for(const auto& item:center.bindings)coordinates.push_back(item.request);
    const auto anchor=search_coordinates(base,*trial,coordinates,request.sample_rate,request.permissions);
    if(!anchor)return true;
    auto entry=stream.entries[witness.stream_index];entry.candidate=*trial;
    std::size_t index=stream.entries.size();
    if(index>=request.budget.seed_attempts){
        std::vector<std::size_t> pure_eq,pure_gain;
        for(std::size_t i=0;i<stream.entries.size();++i){
            if(stopped())return false;
            if(i==witness.stream_index||witness.compensated_stream_index==i)continue;
            const auto& candidate=*stream.entries[i].candidate;
            if(v2_predictable_tonal_effect(base,candidate))pure_eq.push_back(i);
            const auto delta=draft_delta(base,candidate);
            if(delta&&delta->size()==1U&&delta->front().slot==Slot::input_gain)pure_gain.push_back(i);
        }
        if(pure_eq.size()>1U)index=pure_eq.back();
        else if(pure_gain.size()>1U)index=pure_gain.back();
        else return true;
    }
    const auto additive=[&](const SeedStreamEntry& e){return e.candidate->chain.instances().size()>base.chain.instances().size();};
    if(stopped())return false;
    if(index==stream.entries.size()){
        if(additive(entry))++stream.additive;else ++stream.existing;
        stream.entries.push_back(std::move(entry));stream.anchors.push_back(*anchor);
    }else{
        if(additive(stream.entries[index]))--stream.additive;else --stream.existing;
        if(additive(entry))++stream.additive;else ++stream.existing;
        stream.entries[index]=std::move(entry);stream.anchors[index]=*anchor;
    }
    witness.backoff_stream_index=index;witness.backoff_fraction=fraction;
    return valid_host_seed_output(request,stream);
}
} // namespace rgsml::app::l3_automatch::canonical
