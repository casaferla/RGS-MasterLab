#pragma once
#include "multi_secant_signed_diagnostic.hpp"
#include "adaptive_native_gain_round.hpp"

namespace rgsml::app::l3_automatch::engine_v3 {

// Single host-owned budget: anchor, N independent probes, optional
// nomination and one terminal fresh replay. Research-only.
struct MultiSecantTrialSafety final {
    bool available{},peak_pass{},protected_pass{},stereo_required{},stereo_pass{};
    int peak_reason{-1},protected_reason{-1},stereo_reason{-1},low_end_ordinal{-1};
    std::array<std::size_t,27> protected_vetoes{};
    std::optional<double> full_peak;
    std::array<std::optional<double>,4> domain_loss{};
    std::optional<double> integrated_lufs{};
};
// Extra native probes in an explicitly separate diagnostic arm only.
struct MultiSecantPairDiagnostic final {
    std::size_t first{},second{};
    bool attempted{},admitted{},reconciled{};
    std::array<std::optional<double>,4> rms_standardized_interaction{};
    std::array<std::size_t,4> cells{};
};
struct MultiSecantRound final {
    std::vector<MultiSecantPairDiagnostic> pair_diagnostics;
    bool negative_diagnostic_attempted{},negative_diagnostic_admitted{};
    std::optional<SignedSecantDiagnostic> signed_diagnostic;
    std::vector<MultiSecantTrialSafety> trial_safety;
    bool swapped_ticket_refused{};
    std::size_t anchor_attempts{},reflection_attempts{};
    std::vector<int> probe_signs;
    std::vector<std::size_t> modeled_axes;
    std::vector<std::size_t> control_axes;
    bool measured_control_attempted{};
    std::optional<std::size_t> anchor_index;
    AdaptiveGainRound result;
    std::optional<MultiSecantNomination> nomination,recalibrated_nomination;
    bool recalibration_attempted{},recalibration_admitted{};
    std::array<std::optional<double>,4> measured_domain_loss{};
    std::size_t active_retained{};
    std::optional<double> iso_anchor_lufs{},iso_anchor_tds{},iso_selected_tds{},iso_fresh_lufs{},iso_fresh_tds{};
    bool iso_control_attempted{};
    std::optional<double> iso_gain_radius;
    std::vector<double> iso_control_fractions;
    [[nodiscard]] constexpr bool authorizes_apply()const noexcept{return false;}
};

[[nodiscard]] inline std::optional<MultiSecantRound> run_multi_secant_round(
    const canonical::Baseline& baseline,const canonical::CandidateDraft& initial_center,
    const canonical::CoordinateInventory& initial_inventory,std::vector<double> radii,
    const canonical::SeedPermissions& permissions,
    const m10_frozen::P2NativeProductWorkerScope& owners,const OriginalPreparedReferenceNativeFacts& originals,
    const m11_frozen::NativeFixedPopulation& fixed,const ProductNativeOnePassSpec& spec,
    const std::string& generation,const m08_frozen::AmountConfig& amount,
    const std::array<bool,4>& requested,double ceiling,
    const std::atomic<bool>* cancellation=nullptr,
    const std::vector<std::vector<double>>& fallback_fractions={},bool allow_reflection=false,bool allow_reduction=false,bool measured_control=false,bool all_measured_improvements=false,
    const std::vector<std::pair<std::size_t,std::size_t>>& diagnostic_pairs={},
    std::optional<std::size_t> diagnostic_negative_axis={},bool recalibrate=false,bool retain_p2=false,bool edit_drive=false,
    const std::vector<std::size_t>& probe_axes={},const std::vector<int>& initial_probe_signs={},
    std::vector<canonical::CandidateDraft>* research_admitted_drafts=nullptr,bool iso_level=false,
    bool iso_measured_control=false,bool iso_headroom=false) {
    namespace c=canonical;
    const auto stopped=[&]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    const auto n=initial_inventory.bindings.size();
    if(stopped()||n<2U||n>8U||radii.size()!=n||!multi_secant_retained_p2_allowed(baseline,initial_center,initial_inventory,permissions,retain_p2,edit_drive)||fallback_fractions.size()>2U||(all_measured_improvements&&!measured_control))return {};
    if(recalibrate&&(measured_control||!diagnostic_pairs.empty()||!fallback_fractions.empty()))return {};
    // Opt-in lower-cost projection: preserve the entire host inventory and
    // baseline/anchor; skip only explicitly listed unprobed directions.
    if(!probe_axes.empty()&&(probe_axes.size()<2U||probe_axes.size()>=n||
       !std::is_sorted(probe_axes.begin(),probe_axes.end())||
       std::adjacent_find(probe_axes.begin(),probe_axes.end())!=probe_axes.end()||
       probe_axes.back()>=n||allow_reflection||measured_control||recalibrate||edit_drive||
       !diagnostic_pairs.empty()||!fallback_fractions.empty()))return {};
    // Explicit signed schedule is a separate, fixed-budget research arm.
    // No implicit recovery, fallback, pair diagnostics or recalibration.
    if(!initial_probe_signs.empty()&&(initial_probe_signs.size()!=n||
       std::any_of(initial_probe_signs.begin(),initial_probe_signs.end(),[](int sign){return sign!=1&&sign!=-1;})||
       allow_reflection||recalibrate||measured_control||edit_drive||!diagnostic_pairs.empty()||!fallback_fractions.empty()))return {};
    if(research_admitted_drafts&&(!research_admitted_drafts->empty()||
       initial_probe_signs.empty()||measured_control||allow_reflection||recalibrate||
       !diagnostic_pairs.empty()||!fallback_fractions.empty()||edit_drive))return {};
    if((iso_measured_control||iso_headroom)&&!iso_level)return {};
    if(iso_level&&(initial_probe_signs.empty()||research_admitted_drafts||retain_p2||edit_drive||
       !std::all_of(requested.begin(),requested.end(),[](bool v){return v;})))return {};
    const auto probe_count=probe_axes.empty()?n:probe_axes.size();
    if(edit_drive&&(!diagnostic_pairs.empty()||!fallback_fractions.empty()||recalibrate))return {};
    // Pair diagnostics require a full positive-axis receipt prefix, not
    // disabled recovery options. Keep the original search configuration;
    // a used reflection or an incomplete prefix suppresses the pair arm.
    if(diagnostic_pairs.size()+(diagnostic_negative_axis?1U:0U)>6U||
       (diagnostic_negative_axis&&(*diagnostic_negative_axis>=n||diagnostic_pairs.empty()))||(!diagnostic_pairs.empty()&&
       (measured_control||!fallback_fractions.empty())))return {};
    for(std::size_t k=0;k<diagnostic_pairs.size();++k){
        const auto [i,j]=diagnostic_pairs[k];
        if(i>=j||j>=n||(diagnostic_negative_axis&&i!=*diagnostic_negative_axis&&j!=*diagnostic_negative_axis)||std::find(diagnostic_pairs.begin(),diagnostic_pairs.begin()+k,diagnostic_pairs[k])
            !=diagnostic_pairs.begin()+k)return {};
    }
    auto center=initial_center;auto inventory=initial_inventory;
    const auto context=c::qualification_context(owners,fixed,generation,amount,requested,ceiling);
    const auto gate=m11_frozen::assess_native_fixed_targets(fixed,amount,requested);
    if(!context||!gate.valid_current)return {};
    const auto allowed=c::direct_endpoint_permissions(permissions,gate.corrective);
    if(edit_drive&&(!gate.corrective[3]||!allowed.allow_payload_change[6]||
       std::none_of(initial_inventory.bindings.begin(),initial_inventory.bindings.end(),[](const auto& b){
           return b.request.slot==c::Slot::p2&&b.request.field==m09_frozen::NativeField::p2_drive_db;
       })))return {};
    auto graphs=multi_secant_probes(baseline,center,inventory,radii,initial_probe_signs);
    if(!graphs||center.chain.instances().size()!=baseline.chain.instances().size())return {};
    std::vector<std::size_t> editable;
    for(const auto& binding:inventory.bindings){
        const auto pos=c::coordinate_instance_position(center,binding.request);
        if(!pos||!center.chain.instances()[*pos].active())return {};
        editable.push_back(*pos);
    }
    MultiSecantRound run;
    for(std::size_t i=0;i<center.chain.instances().size();++i){
        if(std::find(editable.begin(),editable.end(),i)!=editable.end())continue;
        if(center.chain.instances()[i]!=baseline.chain.instances()[i]||center.bindings[i]!=baseline.bindings[i])return {};
        if(center.chain.instances()[i].active())++run.active_retained;
    }
    const auto fixedCost=m10_frozen::diagnostic_native_target_loss(fixed,fixed.measured_fixed,amount,gate.corrective);
    const auto fixedBalanced=m10_frozen::balanced_native_target_loss(fixedCost,fixedCost);
    if(!fixedBalanced)return {};
    const auto extra_reserve=(std::max)(diagnostic_pairs.size()+(diagnostic_negative_axis?1U:0U),allow_reflection?std::size_t{1}:std::size_t{0});
    const auto cap=probe_count+2U+fallback_fractions.size()+extra_reserve; // shared reserve; never add a second reflection reserve
    const auto total_cap=cap+(recalibrate&&!allow_reflection?1U:0U);
    c::HostTrialBudget budget(total_cap);
    c::HostReceiptStore<c::NativeDraftQualification> receipts(total_cap);
    using Receipt=c::HostReceiptStore<c::NativeDraftQualification>::Receipt;
    auto& out=run.result;
    std::vector<m10_frozen::ExactCacheBytes> seen;
    const auto measure=[&](const c::CandidateDraft& draft)->Receipt{
        if(stopped()||!multi_secant_retained_p2_allowed(baseline,draft,inventory,permissions,retain_p2,edit_drive)||
           !c::direct_endpoint_candidate_permitted(baseline,draft,allowed,gate.corrective)||
           std::find(seen.begin(),seen.end(),draft.candidate_identity)!=seen.end()||!budget.try_claim())return {};
        seen.push_back(draft.candidate_identity);
        const auto evidence=c::evaluate_host_native_trial(baseline,draft,owners,originals,fixed,spec,generation,
            amount,requested,ceiling,true,*context,cancellation);
        AdaptiveGainTrial row;Receipt retained;
        MultiSecantTrialSafety diagnostic;
        if(evidence){
            const auto& safety=evidence->safety;
            diagnostic.available=true;
            diagnostic.peak_pass=safety.peak.passes();
            diagnostic.protected_pass=safety.protected_k.is_admissible();
            diagnostic.stereo_required=safety.stereo_required;
            diagnostic.stereo_pass=!safety.stereo_required||(safety.stereo&&safety.stereo->passes_hard_gate());
            diagnostic.peak_reason=static_cast<int>(safety.peak.reason);
            diagnostic.protected_reason=static_cast<int>(safety.protected_k.reason);
            if(safety.stereo){
                diagnostic.stereo_reason=static_cast<int>(safety.stereo->reason);
                if(safety.stereo->low_end_cutoff_ordinal)
                    diagnostic.low_end_ordinal=static_cast<int>(*safety.stereo->low_end_cutoff_ordinal);
            }
            if(evidence->protection_shadow)diagnostic.protected_vetoes=evidence->protection_shadow->strict_vetoes;
            diagnostic.full_peak=evidence->full_m16_peak;
            diagnostic.domain_loss=evidence->target.domain_loss;
            diagnostic.integrated_lufs=evidence->integrated_lufs;
            row.measured=evidence->target.valid_measured();
            row.balanced_target=m10_frozen::balanced_native_target_loss(fixedCost,evidence->target);
            if(evidence->admissible_diagnostic()){
                retained=receipts.retain(*evidence);row.admitted=static_cast<bool>(retained);
                if(retained&&research_admitted_drafts)research_admitted_drafts->push_back(draft);
            }
        }
        out.trials.push_back(row);run.trial_safety.push_back(diagnostic);return retained;
    };
    const auto finish=[&]{
        out.claims=budget.issued();out.receipts=receipts.size();
        if(stopped()){out.cancelled=true;out.selected.reset();out.fresh.reset();}
    };
    auto anchor=measure(center);
    run.anchor_attempts=out.trials.size();
    // Bounded opt-in fallback. Reject-only evidence never enters the model.
    // Each new anchor must have a fresh, authorized coordinate inventory;
    // no duplicate render and no expansion of the original permission set.
    std::vector<c::CoordinateRequest> requests;
    for(const auto& binding:initial_inventory.bindings)requests.push_back(binding.request);
    for(const auto& fractions:fallback_fractions){
        if(anchor||stopped())break;
        auto alternative=multi_secant_draft(baseline,initial_center,initial_inventory,radii,fractions);
        if(!alternative||!c::direct_endpoint_candidate_permitted(baseline,*alternative,allowed,gate.corrective))continue;
        auto alternative_inventory=c::search_coordinates(baseline,*alternative,requests,initial_inventory.sample_rate,allowed);
        if(!alternative_inventory)continue;
        auto alternative_graphs=multi_secant_probes(baseline,*alternative,*alternative_inventory,radii);
        if(!alternative_graphs||std::any_of(alternative_graphs->begin(),alternative_graphs->end(),[&](const auto& d){
            return std::find(seen.begin(),seen.end(),d.candidate_identity)!=seen.end()||
                !c::direct_endpoint_candidate_permitted(baseline,d,allowed,gate.corrective);}))continue;
        anchor=measure(*alternative);run.anchor_attempts=out.trials.size();
        if(anchor){center=std::move(*alternative);inventory=std::move(*alternative_inventory);graphs=std::move(alternative_graphs);}
    }
    if(!anchor||stopped()){finish();return run;}
    run.anchor_index=out.trials.size()-1U;
    const c::EngineFinalProposal initial{{center,anchor->ticket},{center,anchor->ticket},inventory};
    const auto assessed=c::assess_host_final_proposal(initial,baseline,owners,fixed,*context,allowed,receipts);
    if(!assessed)return {};
    auto best=assessed->anchor_total;auto bestDraft=center;Receipt bestReceipt=anchor;
    std::size_t bestIndex=*run.anchor_index;out.trials[bestIndex].diagnostic_total=best.total;
    if(iso_level){
        run.iso_anchor_lufs=anchor->integrated_lufs;
        run.iso_anchor_tds=iso_tds_cost(fixedCost.domain_loss,anchor->target.domain_loss);
        if(!run.iso_anchor_lufs||!std::isfinite(*run.iso_anchor_lufs)||!run.iso_anchor_tds)return {};
        run.iso_selected_tds=run.iso_anchor_tds;
        if(iso_headroom){
            std::optional<std::size_t> gain;
            for(std::size_t j=0;j<n;++j){
                const auto& request=inventory.bindings[j].request;
                if(request.slot==c::Slot::input_gain&&request.field==m09_frozen::NativeField::gain_db){
                    if(gain)return {};
                    gain=j;
                }
            }
            if(!gain)return {};
            run.iso_gain_radius=iso_headroom_gain_radius(radii[*gain],anchor->full_m16_peak,ceiling);
            if(!run.iso_gain_radius)return {};
            radii[*gain]=*run.iso_gain_radius;
            graphs=multi_secant_probes(baseline,center,inventory,radii,initial_probe_signs);
            if(!graphs)return {};
        }
    }
    const auto consider=[&](const c::CandidateDraft& draft,const Receipt& receipt)->bool{
        if(!receipt)return true;
        const c::EngineFinalProposal offer{{center,anchor->ticket},{draft,receipt->ticket},inventory};
        const auto comparison=c::assess_host_final_proposal(offer,baseline,owners,fixed,*context,allowed,receipts);
        if(!comparison)return false;
        out.trials.back().diagnostic_total=comparison->candidate_total.total;
        bool improve=false;
        if(iso_level){
            const auto tds=iso_tds_cost(fixedCost.domain_loss,receipt->target.domain_loss);
            if(!tds)return false;
            improve=iso_level_within(receipt->integrated_lufs,*run.iso_anchor_lufs)&&
                *tds+1e-12<*run.iso_selected_tds;
            if(improve)run.iso_selected_tds=*tds;
        }else{
            const auto choice=c::choose_final_diagnostic(best,comparison->candidate_total);
            if(!choice)return false;
            improve=*choice==c::SearchFinalChoice::refined;
        }
        if(improve){
            best=comparison->candidate_total;bestDraft=draft;bestReceipt=receipt;bestIndex=out.trials.size()-1U;
        }
        return true;
    };
    std::vector<std::string> tickets{anchor->ticket};
    std::vector<std::pair<double,std::size_t>> measured_improvements;
    run.probe_signs=initial_probe_signs.empty()?std::vector<int>(n,1):initial_probe_signs;
    for(std::size_t i=1;i<graphs->size()&&!stopped();++i){
        if(!probe_axes.empty()&&!std::binary_search(probe_axes.begin(),probe_axes.end(),i-1U))continue;
        const auto before=out.trials.size();
        auto receipt=measure((*graphs)[i]);
        if(!stopped()&&!consider((*graphs)[i],receipt))return {};
        // Only a genuinely measured, safety-refused endpoint can trigger
        // the one reserved reflection. Never learn from rejected evidence.
        if(!receipt&&!stopped()&&allow_reflection&&run.reflection_attempts==0U&&
           out.trials.size()==before+1U&&out.trials.back().measured&&
           run.trial_safety.back().available&&(!run.trial_safety.back().peak_pass||
           !run.trial_safety.back().protected_pass||!run.trial_safety.back().stereo_pass)){
            std::vector<double> fractions(n,0.0);fractions[i-1U]=-1.0;
            const auto reflected=multi_secant_draft(baseline,center,inventory,radii,fractions);
            if(reflected&&c::direct_endpoint_candidate_permitted(baseline,*reflected,allowed,gate.corrective)&&
               std::find(seen.begin(),seen.end(),reflected->candidate_identity)==seen.end()){
                ++run.reflection_attempts;
                receipt=measure(*reflected);
                if(!stopped()&&!consider(*reflected,receipt))return {};
                if(receipt)run.probe_signs[i-1U]=-1;
            }
        }
        if(receipt){
            tickets.push_back(receipt->ticket);run.modeled_axes.push_back(i-1U);
            const auto value=out.trials.back().balanced_target;
            if(value&&*value<assessed->anchor_total.balanced_target)
                measured_improvements.emplace_back(*value,i-1U);
        }
    }
    if(!stopped()&&measured_control){
        // Matched-budget nonpredictive comparator: combine the two best
        // admitted single-axis improvements, or all improving axes in the
        // predeclared stronger control, ranked by measured Jbalanced.
        // No residual projection, no tuning against the known oracle.
        std::sort(measured_improvements.begin(),measured_improvements.end());
        if(measured_improvements.size()>=2U){
            std::vector<double> fractions(n,0.0);
            const auto count=all_measured_improvements?measured_improvements.size():std::size_t{2};
            for(std::size_t k=0;k<count;++k){
                const auto axis=measured_improvements[k].second;
                fractions[axis]=static_cast<double>(run.probe_signs[axis]);
                run.control_axes.push_back(axis);
            }
            const auto draft=multi_secant_draft(baseline,center,inventory,radii,fractions);
            if(draft&&c::direct_endpoint_candidate_permitted(baseline,*draft,allowed,gate.corrective)&&
               std::find(seen.begin(),seen.end(),draft->candidate_identity)==seen.end()){
                run.measured_control_attempted=true;
                const auto extra=measure(*draft);
                if(!stopped()&&!consider(*draft,extra))return {};
            }
        }
    }else if(!stopped()&&(tickets.size()==probe_count+1U||(allow_reduction&&run.modeled_axes.size()>=2U))){
        // Only authenticated measured directions enter the reduced model.
        // The host final assessment still uses the original full inventory.
        std::vector<c::CoordinateRequest> model_requests;
        std::vector<double> model_radii;
        std::vector<int> model_signs;
        for(const auto axis:run.modeled_axes){
            model_requests.push_back(inventory.bindings[axis].request);
            model_radii.push_back(radii[axis]);
            model_signs.push_back(run.probe_signs[axis]);
        }
        const auto model_inventory=c::search_coordinates(baseline,center,model_requests,inventory.sample_rate,allowed);
        if(!model_inventory)return {};
        if(iso_measured_control){
            // Exact shared prefix and same scalar gain solver. Choose a
            // combined edit from observed single-axis TDS improvements
            // only; no multidimensional residual projection for control.
            const auto model_graphs=multi_secant_probes(baseline,center,*model_inventory,model_radii,model_signs);
            if(!model_graphs||model_graphs->size()!=tickets.size())return {};
            std::vector<double> costs,levels;
            std::optional<std::size_t> gain_axis;
            for(std::size_t j=0;j<run.modeled_axes.size();++j){
                const auto& g=(*model_graphs)[j+1U];
                const auto receipt=receipts.find_unique([&](const auto& observed){
                    return observed.ticket==tickets[j+1U]&&observed.candidate_identity==g.candidate_identity&&
                        observed.context&&observed.context->matches(*context)&&observed.admissible_diagnostic();
                });
                if(!receipt||!receipt->integrated_lufs||!std::isfinite(*receipt->integrated_lufs))return {};
                const auto tds=iso_tds_cost(fixedCost.domain_loss,receipt->target.domain_loss);
                if(!tds)return {};
                costs.push_back(*tds);levels.push_back(*receipt->integrated_lufs);
                const auto& binding=model_inventory->bindings[j].request;
                if(binding.slot==c::Slot::input_gain&&binding.field==m09_frozen::NativeField::gain_db){
                    if(gain_axis)return {};
                    gain_axis=j;
                }
            }
            const auto fractions=gain_axis?iso_measured_prefix(*run.iso_anchor_tds,*run.iso_anchor_lufs,
                costs,levels,model_signs,*gain_axis):std::nullopt;
            if(fractions){
                std::vector<double> expanded(n,0.0);
                for(std::size_t j=0;j<run.modeled_axes.size();++j)expanded[run.modeled_axes[j]]=(*fractions)[j];
                const auto draft=multi_secant_draft(baseline,center,inventory,radii,expanded);
                if(draft&&c::direct_endpoint_candidate_permitted(baseline,*draft,allowed,gate.corrective)&&
                   std::find(seen.begin(),seen.end(),draft->candidate_identity)==seen.end()){
                    const auto before=out.trials.size();
                    const auto extra=measure(*draft);
                    run.iso_control_attempted=out.trials.size()==before+1U;
                    if(run.iso_control_attempted)run.iso_control_fractions=std::move(expanded);
                    if(!stopped()&&!consider(*draft,extra))return {};
                }
            }
        }else{
        auto swapped=tickets;std::swap(swapped[1],swapped[2]);
        run.swapped_ticket_refused=!nominate_multi_secant(baseline,center,*model_inventory,model_radii,allowed,owners,fixed,
            *context,receipts,swapped,cancellation,model_signs,seen,nullptr,{},retain_p2,edit_drive,iso_level);
        if(!run.swapped_ticket_refused)return {};
        run.nomination=nominate_multi_secant(baseline,center,*model_inventory,model_radii,allowed,owners,fixed,
            *context,receipts,tickets,cancellation,model_signs,seen,nullptr,{},retain_p2,edit_drive,iso_level);
        if(run.nomination){
            std::vector<double> expanded(n,0.0);
            for(std::size_t j=0;j<run.modeled_axes.size();++j)
                expanded[run.modeled_axes[j]]=run.nomination->fractions[j];
            const auto checked=multi_secant_draft(baseline,center,inventory,radii,expanded);
            if(!checked||checked->candidate_identity!=run.nomination->draft.candidate_identity)return {};
            run.nomination->fractions=std::move(expanded);
        }
        if(run.nomination&&!stopped()&&std::find(seen.begin(),seen.end(),run.nomination->draft.candidate_identity)==seen.end()){
            const auto extra=measure(run.nomination->draft);
            if(!stopped()&&!consider(run.nomination->draft,extra))return {};
            if(recalibrate&&extra&&!stopped()&&run.reflection_attempts==0U&&run.modeled_axes.size()==n){
                run.recalibrated_nomination=nominate_multi_secant(baseline,center,*model_inventory,model_radii,allowed,owners,fixed,
                    *context,receipts,tickets,cancellation,model_signs,seen,&*run.nomination,extra->ticket,retain_p2,edit_drive);
                if(run.recalibrated_nomination){
                    const auto before=out.trials.size();
                    const auto refined=measure(run.recalibrated_nomination->draft);
                    run.recalibration_attempted=out.trials.size()==before+1U;
                    run.recalibration_admitted=static_cast<bool>(refined);
                    if(!stopped()&&!consider(run.recalibrated_nomination->draft,refined))return {};
                }
            }
        }
    }
    }
    // Do not feed pair receipts to the model or the native selection.
    // The original nomination and best receipt have already been decided.
    if(!diagnostic_pairs.empty()&&!stopped()){
        const bool full_positive=tickets.size()==n+1U&&run.reflection_attempts==0U&&
            std::all_of(run.probe_signs.begin(),run.probe_signs.end(),[](int sign){return sign==1;});
        std::optional<c::CandidateDraft> negative_draft;
        Receipt negative_receipt;
        if(full_positive&&diagnostic_negative_axis&&!stopped()){
            std::vector<double> fractions(n,0.0);fractions[*diagnostic_negative_axis]=-1.0;
            negative_draft=multi_secant_draft(baseline,center,inventory,radii,fractions);
            if(negative_draft){
                const auto before=out.trials.size();
                negative_receipt=measure(*negative_draft);
                run.negative_diagnostic_attempted=out.trials.size()==before+1U;
                run.negative_diagnostic_admitted=static_cast<bool>(negative_receipt);
            }
        }
        if(negative_receipt&&run.nomination&&run.nomination->fractions[*diagnostic_negative_axis]<0.0&&!stopped()){
            const auto nominated=receipts.find_unique([&](const auto& observed){
                return observed.candidate_identity==run.nomination->draft.candidate_identity&&
                    observed.context&&observed.context->matches(*context)&&
                    observed.admissible_diagnostic();
            });
            if(nominated){
                std::vector<ReceiptBindingLedger> positive;
                for(std::size_t k=0;k<graphs->size();++k){
                    if(stopped())break;
                    auto ledger=project_host_binding_ledger(receipts,*context,fixed,(*graphs)[k].candidate_identity,tickets[k]);
                    if(!ledger)return {};
                    positive.push_back(std::move(*ledger));
                }
                if(!stopped()){
                    const auto negative=project_host_binding_ledger(receipts,*context,fixed,
                        negative_draft->candidate_identity,negative_receipt->ticket);
                    const auto actual=project_host_binding_ledger(receipts,*context,fixed,
                        run.nomination->draft.candidate_identity,nominated->ticket);
                    if(!negative||!actual)return {};
                    run.signed_diagnostic=diagnose_signed_secant(positive,*negative,*actual,
                        *run.nomination,*diagnostic_negative_axis);
                    if(!run.signed_diagnostic)return {};
                }
            }
        }
        for(const auto& [i,j]:diagnostic_pairs){
            MultiSecantPairDiagnostic diagnostic;diagnostic.first=i;diagnostic.second=j;
            if(full_positive&&(!diagnostic_negative_axis||negative_receipt)&&!stopped()){
                const bool neg_i=diagnostic_negative_axis&&i==*diagnostic_negative_axis;
                const bool neg_j=diagnostic_negative_axis&&j==*diagnostic_negative_axis;
                std::vector<double> fractions(n,0.0);fractions[i]=neg_i?-1.0:1.0;fractions[j]=neg_j?-1.0:1.0;
                const auto draft=multi_secant_draft(baseline,center,inventory,radii,fractions);
                const auto before=out.trials.size();
                if(draft){
                    const auto combined=measure(*draft);
                    diagnostic.attempted=out.trials.size()==before+1U;
                    diagnostic.admitted=static_cast<bool>(combined);
                    if(combined){
                        const auto a=project_host_binding_ledger(receipts,*context,fixed,center.candidate_identity,tickets[0]);
                        const auto b=project_host_binding_ledger(receipts,*context,fixed,
                            neg_i?negative_draft->candidate_identity:(*graphs)[i+1U].candidate_identity,
                            neg_i?negative_receipt->ticket:tickets[i+1U]);
                        const auto c_=project_host_binding_ledger(receipts,*context,fixed,
                            neg_j?negative_draft->candidate_identity:(*graphs)[j+1U].candidate_identity,
                            neg_j?negative_receipt->ticket:tickets[j+1U]);
                        const auto ab=project_host_binding_ledger(receipts,*context,fixed,draft->candidate_identity,combined->ticket);
                        if(!a||!b||!c_||!ab)return {};
                        const auto& rows=a->ledger.rows;
                        if(b->ledger.rows.size()!=rows.size()||c_->ledger.rows.size()!=rows.size()||ab->ledger.rows.size()!=rows.size())return {};
                        std::array<double,4> squared{},mass{};
                        for(std::size_t k=0;k<rows.size();++k){
                            const auto& x=rows[k];const auto& y=b->ledger.rows[k];
                            const auto& z=c_->ledger.rows[k];const auto& w=ab->ledger.rows[k];
                            const auto same=[&](const BindingResidualRow& other){
                                return x.binding_id==other.binding_id&&x.component==other.component&&
                                    x.domain==other.domain&&x.exact_feature_dependency==other.exact_feature_dependency&&
                                    x.required_in_k==other.required_in_k&&x.protected_component==other.protected_component&&
                                    x.corrective==other.corrective&&x.scale==other.scale&&x.support==other.support&&
                                    x.configured_mass==other.configured_mass;
                            };
                            if(!same(y)||!same(z)||!same(w))return {};
                            if(!x.required_in_k||!x.corrective||x.protected_component)continue;
                            const auto d=static_cast<std::size_t>(x.domain);
                            if(d>=4U||!x.candidate_z||!y.candidate_z||!z.candidate_z||!w.candidate_z||
                               !std::isfinite(x.scale)||x.scale<=0.0)return {};
                            const double weight=x.support*x.configured_mass;
                            const double interaction=(*w.candidate_z-*y.candidate_z-*z.candidate_z+*x.candidate_z)/x.scale;
                            if(!std::isfinite(weight)||weight<0.0||!std::isfinite(interaction))return {};
                            squared[d]+=weight*interaction*interaction;mass[d]+=weight;++diagnostic.cells[d];
                        }
                        for(std::size_t d=0;d<4U;++d)if(mass[d]>0.0){
                            const double rms=std::sqrt(squared[d]/mass[d]);
                            if(!std::isfinite(rms))return {};
                            diagnostic.rms_standardized_interaction[d]=rms;
                        }
                        diagnostic.reconciled=true;
                    }
                }
            }
            run.pair_diagnostics.push_back(diagnostic);
        }
    }
    finish();
    if(budget.denied()||out.claims!=out.trials.size()||run.trial_safety.size()!=out.trials.size())return {};
    if(out.cancelled)return run;
    if(iso_level){
        if(!run.iso_selected_tds||!run.iso_anchor_tds||
           !(*run.iso_selected_tds+1e-12<*run.iso_anchor_tds))return run;
    }else if(!(best.balanced_target<*fixedBalanced))return run;
    out.selected=bestIndex;run.measured_domain_loss=bestReceipt->target.domain_loss;
    receipts.clear();++out.fresh_attempts;
    out.fresh=c::FreshNativeReplay::execute(baseline,bestDraft,*bestReceipt,owners,originals,fixed,spec,
        generation,amount,requested,ceiling,true,cancellation);
    if(iso_level&&out.fresh){
        run.iso_fresh_lufs=out.fresh->evidence().integrated_lufs;
        run.iso_fresh_tds=iso_tds_cost(fixedCost.domain_loss,out.fresh->evidence().target.domain_loss);
        if(!iso_level_within(run.iso_fresh_lufs,*run.iso_anchor_lufs)||!run.iso_fresh_tds||
           !(*run.iso_fresh_tds+1e-12<*run.iso_anchor_tds))out.fresh.reset();
    }
    if(stopped()){out.cancelled=true;out.selected.reset();out.fresh.reset();}
    return run;
}
} // namespace rgsml::app::l3_automatch::engine_v3
