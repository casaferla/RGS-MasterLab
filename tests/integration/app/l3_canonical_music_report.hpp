#pragma once
#include "internal/l3_canonical_qt_diagnostic.hpp"
#include "internal/l3_canonical_d12_risk.hpp"
#include "internal/l3_canonical_endpoint_observations.hpp"
#include <QDebug>
#include <limits>

namespace rgsml::app::l3_automatch::canonical::music_report {
inline void proximity(const char* role,const m08_frozen::NativeProximityPopulationResult& value) {
    for(std::size_t d=0;d<value.domains.size();++d) {
        const auto& item=value.domains[d];
        qInfo("Canonical music proximity role=%s domain=%zu requested=%d available=%d raw_pct=%.12g coverage=%.12g reason=%d",
            role,d,item.requested?1:0,item.proximity.comparable()?1:0,
            100.0*item.proximity.raw.value_or(std::numeric_limits<double>::quiet_NaN()),
            item.effective_coverage.value_or(std::numeric_limits<double>::quiet_NaN()),static_cast<int>(item.proximity.reason));
    }
    const auto global=m08_frozen::report_requested_domains(value.domains);
    qInfo("Canonical music total role=%s completeness=%d raw_pct=%.12g structural_coverage=%.12g",
        role,static_cast<int>(global.completeness),
        100.0*global.conditional_comparable_proximity.value_or(std::numeric_limits<double>::quiet_NaN()),
        global.structural_coverage);
}
inline void target(const char* role,const m10_frozen::TargetCost& value) {
    qInfo("Canonical music target role=%s measured=%d raw=%.12g",role,value.valid_measured()?1:0,
        value.j_target.value_or(std::numeric_limits<double>::quiet_NaN()));
    for(std::size_t d=0;d<value.domain_loss.size();++d)
        qInfo("Canonical music loss role=%s domain=%zu raw=%.12g coverage=%.12g",role,d,
            value.domain_loss[d].value_or(std::numeric_limits<double>::quiet_NaN()),
            value.effective_coverage[d].value_or(std::numeric_limits<double>::quiet_NaN()));
}
inline void protection_shadow(const char* phase,std::size_t index,const AttemptObservation& a) {
    constexpr auto nan=std::numeric_limits<double>::quiet_NaN();
    const auto& shadow=a.protection_shadow;
    qInfo("Canonical music protection shadow phase=%s index=%zu available=%d rows=%zu strict=%d moderate=%d flexible=%d d12_only_3x=%d strict_reason=%d first_bad=%lld",
        phase,index,shadow?1:0,shadow?shadow->rows.size():0U,
        shadow&&shadow->strict?1:0,shadow&&shadow->moderate?1:0,
        shadow&&shadow->flexible?1:0,shadow&&shadow->d12_only_3x?1:0,
        static_cast<int>(a.protected_reason.reason),
        a.protected_reason.first_bad_canonical_index?static_cast<long long>(*a.protected_reason.first_bad_canonical_index):-1LL);
    if(shadow) {
        for(const auto& row:shadow->rows) {
            const auto& g=row.guard;
            qInfo("Canonical music protection row phase=%s index=%zu binding=%zu component=%zu protected=%d p=%.17g g=%.17g f=%.17g c=%.17g deadband=%.17g slack=%.17g margin=%.17g support=%.17g mass=%.17g scale=%.17g excess=%.17g delta_rho_gold=%.17g selector_available=%d selector=%s",
                phase,index,row.binding_index,row.component_index,g.protected_by_m11_mask?1:0,
                g.prepared_z,g.gold_z,g.fixed_z,g.candidate_z,g.frozen_deadband,g.extra_perceptual_slack,g.artistic_soft_margin,
                row.support,row.mass,row.scale,row.v1_excess.value_or(nan),row.delta_rho_gold.value_or(nan),
                row.selector.empty()?0:1,row.selector.c_str());
        }
        for(std::size_t d=0;d<4U;++d)
            qInfo("Canonical music protection cost phase=%s index=%zu domain=%zu max_ratio=%.17g weighted_square=%.17g",
                phase,index,d,shadow->max_ratio[d],shadow->weighted_square[d]);
    }
    const auto risk=shadow?measured_d12_risk(*shadow):std::optional<D12Risk>{};
    qInfo("Canonical music d12 risk phase=%s index=%zu available=%d measured=%zu protected_count=%zu strict_vetoes=%zu zero_margin_excess=%zu maximum_margin_ratio=%.17g weighted_square=%.17g max_absolute_raw_rho_delta=%.17g",
        phase,index,risk?1:0,risk?risk->measured:0U,risk?risk->protected_count:0U,
        risk?risk->strict_vetoes:0U,risk?risk->zero_margin_excess:0U,
        risk?risk->maximum_margin_ratio:nan,risk?risk->weighted_square:nan,
        risk?risk->max_absolute_raw_rho_delta:nan);
    const auto& raw=a.stereo_raw;
    qInfo("Canonical music stereo safety phase=%s index=%zu required=%d available=%d reason=%d cutoff=%d",
        phase,index,a.stereo_required?1:0,raw?1:0,
        a.stereo_reason?static_cast<int>(a.stereo_reason->reason):-1,
        a.stereo_reason&&a.stereo_reason->low_end_cutoff_ordinal?
            static_cast<int>(*a.stereo_reason->low_end_cutoff_ordinal):-1);
    if(raw) {
        qInfo("Canonical music stereo broadband phase=%s index=%zu current=%d stereo=%d no_haas=%d prepared_p10=%.17g candidate_p10=%.17g prepared_negative=%.17g candidate_negative=%.17g",
            phase,index,raw->exact_current_source_candidate_and_canonical_safety_revision?1:0,
            raw->source_and_candidate_stereo?1:0,raw->no_forbidden_decorrelation_or_haas?1:0,
            raw->prepared_correlation_p10_raw.value_or(nan),raw->candidate_correlation_p10_raw.value_or(nan),
            raw->prepared_negative_correlation_occupancy.value_or(nan),raw->candidate_negative_correlation_occupancy.value_or(nan));
        for(std::size_t cutoff=0;cutoff<3U;++cutoff)
            qInfo("Canonical music stereo cutoff phase=%s index=%zu ordinal=%zu prepared_width=%.17g candidate_width=%.17g prepared_rho=%.17g candidate_rho=%.17g zero_side=%d",
                phase,index,cutoff,raw->prepared_low_end_width[cutoff].value_or(nan),raw->candidate_low_end_width[cutoff].value_or(nan),
                raw->prepared_low_end_rho[cutoff].value_or(nan),raw->candidate_low_end_rho[cutoff].value_or(nan),
                raw->prepared_low_end_exact_zero_side[cutoff]?1:0);
    }
}
inline void observation(const char* phase,std::size_t index,const AttemptObservation& a) {
    qInfo("Canonical music observation phase=%s index=%zu raw=%.12g peak=%.17g peak_pass=%d protected_pass=%d stereo_required=%d stereo_pass=%d peak_reason=%d ceiling_db_tp=%.17g measured_l01_db=%.17g",
        phase,index,a.raw_target.value_or(std::numeric_limits<double>::quiet_NaN()),
        a.full_m16_peak.value_or(std::numeric_limits<double>::quiet_NaN()),a.peak_pass?1:0,
        a.protected_pass?1:0,a.stereo_required?1:0,a.stereo_pass?1:0,static_cast<int>(a.peak_reason),
        a.independent_ceiling.value_or(std::numeric_limits<double>::quiet_NaN()),
        a.measured_l01_db.value_or(std::numeric_limits<double>::quiet_NaN()));
    protection_shadow(phase,index,a);
    for(std::size_t d=0;d<a.domain_target.size();++d)
        qInfo("Canonical music trial domain phase=%s index=%zu domain=%zu loss=%.12g raw_pct=%.12g",
            phase,index,d,a.domain_target[d].value_or(std::numeric_limits<double>::quiet_NaN()),
            100.0*a.domain_proximity[d].value_or(std::numeric_limits<double>::quiet_NaN()));
}
inline std::string graph_digest(const m10_frozen::ExactCacheBytes& bytes) {
    return core::sha256_hex(std::as_bytes(std::span{bytes}));
}
inline void scheduled(const NativeScheduledSearch& result) {
    const auto& run=result.experiment;
    qInfo("Canonical music adaptive dynamics available=%d",result.adaptive_expansion_available?1:0);
    qInfo("Canonical music corrective tonal=%d dynamics=%d stereo=%d loudness=%d",
        result.corrective_domains[0]?1:0,result.corrective_domains[1]?1:0,
        result.corrective_domains[2]?1:0,result.corrective_domains[3]?1:0);
    for(const auto& item:result.tonal_refit_audit)
        qInfo("Canonical music tonal refit prefix=%zu moves=%zu initial_proxy=%.17g final_proxy=%.17g changed=%d geometry_moves=%zu gain_only_proxy=%.17g",
            item.prefix,item.moves,item.initial_proxy_cost,item.final_proxy_cost,item.changed?1:0,item.geometry_moves,item.gain_only_proxy_cost);
    qInfo("Canonical music gain context fixed_peak=%.17g residual_db=%.17g prior_gain_db=%.17g",
        result.gain_context.fixed_peak_linear.value_or(std::numeric_limits<double>::quiet_NaN()),
        result.gain_context.residual_db.value_or(std::numeric_limits<double>::quiet_NaN()),
        result.gain_context.prior_input_gain_db);
    qInfo("Canonical music concurrency outcome parallel_requested=%d companion_completed=%zu serial_fallbacks=%zu",
        run.search.parallel_seeds_requested?1:0,run.search.companion_seed_completions,run.search.serial_seed_fallbacks);
    for(std::size_t i=0;i<result.stream.size();++i) {
        const auto& entry=result.stream[i];const auto& f=entry.request.family;
        qInfo("Canonical music seed index=%zu disposition=%d tonal=%u spectral=%u comp=%d transient=%d side=%u stereo=%u loudness=%d gain_destination=%d gain_fraction=%.17g",
            i,static_cast<int>(entry.disposition),static_cast<unsigned>(f.tonal_eq_prefix),
            static_cast<unsigned>(f.spectral_dynamic_eq_prefix),static_cast<int>(f.macro),static_cast<int>(f.micro),
            static_cast<unsigned>(f.stereo_side_eq_prefix),static_cast<unsigned>(f.stereo_mode_index),
            static_cast<int>(f.loudness),static_cast<int>(entry.request.gain_destination),entry.request.gain_fraction);
        if(entry.candidate) {
            qInfo("Canonical music seed graph index=%zu sha256=%s",i,
                graph_digest(entry.candidate->candidate_identity).c_str());
            const auto nodes=entry.candidate->chain.instances();
            qInfo("Canonical music graph baseline seed=%zu sha256=%s revision=%llu",i,
                graph_digest(entry.candidate->baseline_identity).c_str(),
                static_cast<unsigned long long>(entry.candidate->chain.revision()));
            for(std::size_t slot=0;slot<nodes.size();++slot) {
                const auto params=dsp::encode_module_parameters_json(entry.candidate->bindings[slot].parameters);
                if(!params)continue;
                const auto digest=core::sha256_hex(std::as_bytes(std::span{*params.value()}));
                qInfo("Canonical music graph slot seed=%zu slot=%zu id=%s bypass=%d params_sha256=%s",i,slot,
                    nodes[slot].instance_id().uuid().to_string().c_str(),nodes[slot].user_bypass()?1:0,digest.c_str());
                // Exact typed payload only; no source PCM or private paths.
                qInfo("Canonical music graph payload seed=%zu slot=%zu %s",i,slot,params.value()->c_str());
            }
        }
    }
    for(const auto& trial:run.search.screen.trials) {
        qInfo("Canonical music seed trial index=%zu measured=%d admissible=%d balanced=%.17g elapsed_us=%lld",
            trial.stream_index,trial.measured?1:0,trial.admissible?1:0,
            trial.balanced_target.value_or(std::numeric_limits<double>::quiet_NaN()),static_cast<long long>(trial.elapsed_us));
        if(trial.observation)observation("seed",trial.stream_index,*trial.observation);
    }
    const auto& nominations=result.archive_nominations;
    const auto report_center=[&](const char* role,std::optional<std::size_t> index) {
        if(!index||*index>=result.stream.size()||!result.stream[*index].candidate)return;
        qInfo("Canonical music archive center role=%s index=%zu sha256=%s",
            role,*index,graph_digest(result.stream[*index].candidate->candidate_identity).c_str());
    };
    report_center("overall",nominations.overall);
    report_center("tonal",nominations.tonal);
    report_center("dynamics",nominations.dynamics);
    report_center("active_gain_joint",nominations.active_gain_joint);
    if(run.search.complements) {
        const auto& round=*run.search.complements;
        for(std::size_t i=0;i<round.attempts.size();++i) {
            const auto& item=round.attempts[i];const auto& trial=item.trial;
            qInfo("Canonical music complement trial index=%zu parent=%zu donor=%zu advantage_pp=%.17g measured=%d admissible=%d balanced=%.17g chosen=%d elapsed_us=%lld",
                i,item.proposal.parent_index,item.proposal.complement_index,100.0*item.proposal.best_domain_advantage,
                trial.measured?1:0,trial.admissible?1:0,
                trial.balanced_target.value_or(std::numeric_limits<double>::quiet_NaN()),
                round.winner&&*round.winner==i?1:0,static_cast<long long>(trial.elapsed_us));
            qInfo("Canonical music complement graph index=%zu sha256=%s",i,
                graph_digest(item.proposal.draft.candidate_identity).c_str());
            if(trial.observation)observation("complement",i,*trial.observation);
        }
    }
    if(run.search.peak_repairs) {
        const auto& round=*run.search.peak_repairs;
        for(std::size_t i=0;i<round.attempts.size();++i){
            const auto& item=round.attempts[i];const auto& trial=item.trial;
            qInfo("Canonical music repair trial index=%zu parent=%zu parent_peak=%.17g attenuation_db=%.17g prior_gain_db=%.17g parent_gain_db=%.17g repaired_gain_db=%.17g measured=%d admissible=%d balanced=%.17g chosen=%d elapsed_us=%lld",
                i,item.proposal.parent_index,item.proposal.measured_peak,item.proposal.attenuation_db,
                item.proposal.prior_gain_db,item.proposal.parent_gain_db,item.proposal.repaired_gain_db,
                trial.measured?1:0,trial.admissible?1:0,
                trial.balanced_target.value_or(std::numeric_limits<double>::quiet_NaN()),
                round.winner&&*round.winner==i?1:0,static_cast<long long>(trial.elapsed_us));
            qInfo("Canonical music repair graph index=%zu sha256=%s",i,
                graph_digest(item.proposal.draft.candidate_identity).c_str());
            if(trial.observation)observation("repair",i,*trial.observation);
        }
    }
    if(run.search.tonal_gain) {
        const auto& round=*run.search.tonal_gain;
        for(std::size_t i=0;i<round.attempts.size();++i) {
            const auto& item=round.attempts[i];const auto& p=item.proposal;const auto& t=item.trial;
            const auto& gain=std::get<dsp::GainParameters>(p.draft.bindings[0].parameters);
            qInfo("Canonical music tonal gain trial index=%zu parent=%zu parent_l01_db=%.17g target_l01_db=%.17g parent_peak=%.17g gain_db=%.17g measured=%d admissible=%d balanced=%.17g chosen=%d elapsed_us=%lld",
                i,p.parent_index,p.parent_l01_db,p.target_l01_db,p.parent_peak,gain.gain_db(),
                t.measured?1:0,t.admissible?1:0,t.balanced_target.value_or(std::numeric_limits<double>::quiet_NaN()),
                round.winner&&*round.winner==i?1:0,static_cast<long long>(t.elapsed_us));
            qInfo("Canonical music tonal gain graph index=%zu sha256=%s",i,graph_digest(p.draft.candidate_identity).c_str());
            if(t.observation)observation("tonal_gain",i,*t.observation);
        }
    }
    if(run.search.refinement_evidence) {
        const char* role=run.search.tonal_gain&&run.search.tonal_gain->winner?"tonal_gain":
            run.search.peak_repairs&&run.search.peak_repairs->winner?"repair":"complement";
        qInfo("Canonical music winner graph role=%s sha256=%s",role,
            graph_digest(run.search.refinement_evidence->candidate_identity).c_str());
        target(role,run.search.refinement_evidence->target);
        proximity(role,run.search.refinement_evidence->proximity);
    }
    const CandidateDraft* start=nullptr;
    const char* start_role="seed";
    if(run.search.refinement_seed) {
        start=&*run.search.refinement_seed;
        start_role=run.search.tonal_gain&&run.search.tonal_gain->winner?"tonal_gain":
            run.search.peak_repairs&&run.search.peak_repairs->winner?"repair":"complement";
    } else if(run.search.screen.winner&&*run.search.screen.winner<result.stream.size()&&
              result.stream[*run.search.screen.winner].candidate) {
        start=&*result.stream[*run.search.screen.winner].candidate;
    }
    if(start&&!run.search.cancelled) {
        const auto nodes=start->chain.instances();
        unsigned active_mask=0U;
        for(std::size_t i=0;i<nodes.size()&&i<7U;++i)
            if(nodes[i].active())active_mask|=1U<<i;
        const auto& gain=std::get<dsp::GainParameters>(start->bindings[0].parameters);
        qInfo("Canonical music IDIR start role=%s sha256=%s active_mask=%u input_gain_db=%.17g",
            start_role,graph_digest(start->candidate_identity).c_str(),active_mask,gain.gain_db());
    }
    if(run.search.refinement) {
        const auto& ledger=run.search.refinement->ledger;
        for(std::size_t i=0;i<ledger.attempts.size();++i) {
            const auto& item=ledger.attempts[i];
            qInfo("Canonical music IDIR trial index=%zu slot=%d measured=%d admissible=%d accepted=%d elapsed_us=%lld gain_coupled=%d pass_index=%u",
                i,static_cast<int>(item.block),item.measured?1:0,item.admissible?1:0,item.accepted?1:0,static_cast<long long>(item.elapsed_us),item.gain_coupled?1:0,item.pass_index);
            qInfo("Canonical music IDIR graph index=%zu center=%s trial=%s",i,
                graph_digest(item.center_identity).c_str(),graph_digest(item.trial_identity).c_str());
            if(item.observation)observation("idir",i,*item.observation);
        }
        qInfo("Canonical music IDIR summary passes=%u stop=%d accepted=%zu",
            ledger.passes,static_cast<int>(ledger.stop),ledger.accepted_count());
        if(ledger.eligible_slot_mask)
            qInfo("Canonical music IDIR eligibility slot_mask=%u coupled_proposed=%zu coupled_dispatched=%zu",
                *ledger.eligible_slot_mask,ledger.coupled_blocks_proposed,ledger.coupled_blocks_dispatched);
    }
    if(run.search.screen.evidence) {
        qInfo("Canonical music winner graph role=seed sha256=%s",
            graph_digest(run.search.screen.evidence->candidate_identity).c_str());
        target("seed",run.search.screen.evidence->target);
        proximity("seed",run.search.screen.evidence->proximity);
    }
    if(run.selected_evidence) {
        qInfo("Canonical music winner graph role=selected sha256=%s",
            graph_digest(run.selected_evidence->candidate_identity).c_str());
        qInfo("Canonical music fingerprint role=selected sha256=%s",
            numerical_population_digest(run.selected_evidence->native_population).c_str());
        target("selected",run.selected_evidence->target);
        proximity("selected",run.selected_evidence->proximity);
        observation("selected",0U,summarize_attempt(*run.selected_evidence));
    }
    if(run.total) {
        qInfo("Canonical music cost raw=%.12g balanced=%.12g R=%.12g C=%.12g total=%.12g modules=%zu bands=%zu",
            run.total->raw_target,run.total->balanced_target,run.total->reference_distance,
            run.total->complexity,run.total->total,static_cast<std::size_t>(run.total->delta.modules),
            static_cast<std::size_t>(run.total->delta.bands));
        for(std::size_t d=0;d<run.total->margin_penalty.size();++d)
            qInfo("Canonical music margin domain=%zu penalty=%.12g",d,run.total->margin_penalty[d]);
    }
    if(run.fresh) {
        qInfo("Canonical music winner graph role=fresh sha256=%s",
            graph_digest(run.fresh->evidence().candidate_identity).c_str());
        qInfo("Canonical music fingerprint role=fresh sha256=%s",
            numerical_population_digest(run.fresh->evidence().native_population).c_str());
        target("fresh",run.fresh->evidence().target);
        proximity("fresh",run.fresh->evidence().proximity);
        observation("fresh",0U,summarize_attempt(run.fresh->evidence()));
        const auto& gate=run.fresh->conformance();
        qInfo("Canonical music fresh conformance context=%d independent_ticket=%d safety=%d bindings=%d proximity=%d",
            gate.same_context?1:0,gate.independent_ticket?1:0,gate.safety_pass?1:0,
            gate.bindings.complete_passing_evidence()?1:0,gate.proximity.all_required_pass()?1:0);
    }
    const auto endpoint=observed_endpoint(run.search);
    qInfo("Canonical music observed endpoint admissible=%zu complete=%zu simultaneous_min_pct=%.17g",
        endpoint.admissible_observations,endpoint.complete_observations,
        100.0*endpoint.simultaneous_min.value_or(std::numeric_limits<double>::quiet_NaN()));
    for(std::size_t d=0;d<4U;++d)
        qInfo("Canonical music observed endpoint domain=%zu independent_max_pct=%.17g simultaneous_pct=%.17g",d,
            100.0*endpoint.independent_max[d].value_or(std::numeric_limits<double>::quiet_NaN()),
            100.0*endpoint.simultaneous_scores[d].value_or(std::numeric_limits<double>::quiet_NaN()));
    std::int64_t lane_work=0;
    for(const auto& trial:run.search.screen.trials)lane_work+=trial.elapsed_us;
    qInfo("Canonical music phase timing seed_wall_us=%lld seed_lane_work_us=%lld idir_wall_us=%lld",
        static_cast<long long>(run.search.screen.wall_elapsed_us.value_or(-1)),
        static_cast<long long>(lane_work),static_cast<long long>(run.search.idir_wall_us.value_or(-1)));
    qInfo("Canonical music performance first_seed_admissible_us=%lld fresh_us=%lld",
        static_cast<long long>(run.search.screen.first_admissible_us.value_or(-1)),
        static_cast<long long>(run.fresh_elapsed_us));
    qInfo("Canonical music result ready=%d seed_trials=%zu complement_trials=%zu repair_trials=%zu tonal_gain_trials=%zu idir_trials=%zu qualification_attempts=%zu fresh_attempts=%zu total_attempts=%zu no_improvement=%d refinement_unavailable=%d cancelled=%d",
        run.diagnostic_candidate_ready()?1:0,run.search.screen.trials.size(),
        run.search.complements?run.search.complements->attempts.size():std::size_t{0},
        run.search.peak_repairs?run.search.peak_repairs->attempts.size():std::size_t{0},
        run.search.tonal_gain?run.search.tonal_gain->attempts.size():std::size_t{0},
        run.search.refinement?run.search.refinement->ledger.attempts.size():std::size_t{0},
        run.search.qualification_attempts,run.fresh_attempts,run.total_attempts(),
        run.search.no_improvement?1:0,run.search.refinement_unavailable?1:0,run.search.cancelled?1:0);
}
} // namespace rgsml::app::l3_automatch::canonical::music_report
