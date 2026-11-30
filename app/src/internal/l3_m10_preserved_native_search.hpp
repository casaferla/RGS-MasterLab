#pragma once
// Real Product-native M10 evaluation without optimizing user P2.
// Same exact-cache and attempt accounting as the frozen refiner.
#include "l3_m10_p2_bound_native_worker_score.hpp"
#include "l3_m10_p2_actual_m16_guard.hpp"
#include "l3_m10_exact_native_graph_content.hpp"
#include "l3_m10_p2_canonical_trial_ticket.hpp"
#include "l3_m11_native_fixed_assessment.hpp"
#include "l3_m10_native_scope_key.hpp"
#include "l3_serial_prefix_resource.hpp"
#include "l3_native_trial_quality_audit.hpp"
#include <chrono>
#include <array>

namespace rgsml::app::l3_automatch::m10_frozen {
struct PreservedNativeGraph final {
    dsp::ProcessingChain linked;
    std::vector<dsp::ModuleExecutionBinding> bindings;
};
// Single worker-local PCM snapshot, never two retained tracks. Promote
// from fixed to a final-P2 input cache only on repeated exact upstream
// content, so arbitrary coordinate changes do not thrash prefix creation.
struct NativeFixedPrefixCache final {
    struct Selection final {
        const M10ExactFixedPrefix* fixed{};
        const M10P2ExactPrefix* pre_p2{};
    };
    m10_p2_memory::SerialPrefixResource resources;
    bool attempted{},owned_prefix_disabled{};
    std::optional<M10ExactFixedPrefix> prefix;
    std::optional<M10P2ExactPrefix> owned_prefix;
    std::optional<ExactCacheBytes> previous_owned_upstream;
    std::uint32_t hits{},pre_p2_hits{};
    ~NativeFixedPrefixCache() {
        owned_prefix.reset();prefix.reset();resources.release_after_destruction();
    }
    template<class Prefix,class Create>
    [[nodiscard]] bool create_prefix(std::optional<Prefix>& destination,
        std::size_t pcm_bytes,Create&& create) {
        std::optional<m10_p2_memory::OwnerReservedPrefixBudget> grant;
#if defined(_WIN32)
        grant=resources.acquire_current(pcm_bytes);
        if(!grant)return false;
#else
        (void)pcm_bytes; // retain historical portable serial fallback
#endif
        try {
            auto created=create(grant);
            if(created) {
                destination.emplace(std::move(*created.value()));
                return true;
            }
        }catch(const std::bad_alloc&){}
        resources.release_after_destruction();
        return false;
    }
    [[nodiscard]] Selection lookup(const M10P2RealNativeProductJob& job,
        const audio::AudioBufferView& source) {
        const auto frames=source.frame_count().value();
        const auto channels=source.format().channel_count();
        if(frames<=0||channels<1U||channels>2U||
           static_cast<std::uint64_t>(frames)>std::numeric_limits<std::size_t>::max()/
               (static_cast<std::size_t>(channels)*sizeof(double)))return {};
        const auto pcm_bytes=static_cast<std::size_t>(frames)*channels*sizeof(double);
        if(owned_prefix&&job.matches_exact_pre_p2_prefix(*owned_prefix)) {
            ++pre_p2_hits;return {nullptr,&*owned_prefix};
        }
        if(owned_prefix){owned_prefix.reset();resources.release_after_destruction();}
        const auto upstream=owned_prefix_disabled?std::nullopt:job.exact_owned_p2_upstream_content();
        const bool repeated=upstream&&previous_owned_upstream&&*upstream==*previous_owned_upstream;
        previous_owned_upstream=upstream;
        if(repeated) {
            if(prefix){prefix.reset();resources.release_after_destruction();}
            attempted=false;
            if(create_prefix(owned_prefix,pcm_bytes,[&](auto grant){
                return job.prepare_exact_pre_p2_prefix(std::nullopt,grant);
            })) {
                ++pre_p2_hits;return {nullptr,&*owned_prefix};
            }
            owned_prefix_disabled=true;
        }
        if(!attempted) {
            attempted=true;
            (void)create_prefix(prefix,pcm_bytes,[&](auto grant){
                return job.prepare_exact_fixed_prefix(std::nullopt,grant);
            });
        }
        if(!prefix||!job.matches_exact_fixed_prefix(*prefix))return {};
        ++hits;return {&*prefix,nullptr};
    }
};
struct NativeOwnedP2EvaluationCounts final {
    std::uint32_t attempted{},complete{},cache_hits{};
};
// Monotonic diagnostics only. Never used by ranking, budget, cache
// identity, hard gates or owner publication.
struct NativeSearchPerformance final {
    using Clock=std::chrono::steady_clock;
    std::optional<Clock::time_point> start;
    std::optional<std::int64_t> first_admissible_ms;
    std::optional<std::int64_t> last_attempt_ms;
    std::uint32_t attempted{},completed{},failed{},cache_hits{};
    std::uint32_t evaluator_preflight_rejections{},budget_refusals{};
    std::array<std::uint32_t,6> native_cost_reasons{};
    std::array<std::string,6> first_native_failure_details{};
    std::vector<std::string> native_trial_diagnostics;
    NativeTrialQualityAudit trial_quality;
    std::uint32_t recovery_attempted{},recovery_admitted{};
    bool product_recovery_v2{};
    std::uint32_t candidate_pairs{},candidate_pair_attempts{},candidate_pair_overlaps{},candidate_pair_memory_samples{};
    std::uint32_t same_topology_candidate_pairs{},fixed_center_candidate_pairs{};
    std::uint32_t shared_companion_dispatches{};
    std::int64_t candidate_pair_overlap_us{};
    std::uint64_t candidate_pair_peak_ws{},candidate_pair_peak_pagefile{};
    void observe_native_cost(const P2NativeCostResult& score,const PreservedNativeGraph* graph=nullptr,
        const NativeOnePassTiming* timing=nullptr,std::int64_t prefix_us=0,std::int64_t total_us=0,
        bool dedicated_worker=false) {
        const auto i=static_cast<std::size_t>(score.reason);
        if(i>=native_cost_reasons.size())return;
        ++native_cost_reasons[i];
        trial_quality.observe(graph?native_trial_role_mask(graph->linked,graph->bindings):std::nullopt,
            i,score.complete_measured(),score.target,static_cast<std::size_t>(score.refusal_stage),
            score.authoritative_reason?std::optional<std::size_t>{static_cast<std::size_t>(*score.authoritative_reason)}:std::nullopt);
        if(first_native_failure_details[i].empty()&&!score.failure_detail.empty())
            first_native_failure_details[i]=score.failure_detail.substr(0,260);
        if(native_trial_diagnostics.size()<kMaxRenderAnalyzeAttempts) {
            std::string line="trial "+std::to_string(native_trial_diagnostics.size()+1)+
                " reason="+std::to_string(i)+" graph=";
            if(graph)for(const auto& node:graph->linked.instances()) {
                if(node.active())line+=std::string(node.module_type_id())+" ";
            }
            if(graph)for(const auto& binding:graph->bindings) {
                if(const auto* gain=std::get_if<dsp::GainParameters>(&binding.parameters))
                    line+="Gain_dB="+std::to_string(gain->gain_db())+" ";
                if(const auto* limiter=std::get_if<dsp::StreamingTruePeakLimiterParameters>(&binding.parameters))
                    line+="P2_ceiling_dBTP="+std::to_string(limiter->ceiling_db_tp())+
                        " P2_drive_dB="+std::to_string(limiter->drive_db())+
                        " P2_margin_pct="+std::to_string(limiter->margin_percent())+" ";
            }
            if(score.measured)line+="J="+std::to_string(score.measured->total_j)+
                " Jtarget="+std::to_string(score.measured->target_j);
            if(timing) {
                line+=" profile_us prefix="+std::to_string(prefix_us)+
                    " render="+std::to_string(timing->render_us)+
                    " m19_m16="+std::to_string(timing->m19_m16_us)+
                    " m20="+std::to_string(timing->m20_us)+
                    " p04="+std::to_string(timing->p04_us)+
                    " evaluator="+std::to_string(total_us)+
                    " dedicated_worker="+(dedicated_worker?"1":"0")+
                    " analyzer_pair="+(timing->analyzer_pair_dedicated?"1":"0")+
                    " analyzer_overlap_us="+std::to_string(timing->analyzer_overlap_us)+
                    " analyzer_worker_sequence="+std::to_string(timing->analyzer_worker_sequence);
                if(timing->analyzer_memory_before&&timing->analyzer_memory_after){
                    const auto& b=*timing->analyzer_memory_before;
                    const auto& a=*timing->analyzer_memory_after;
                    line+=" analyzer_ws_before="+std::to_string(b.working_set)+
                        " analyzer_ws_after="+std::to_string(a.working_set)+
                        " process_peak_ws="+std::to_string(a.peak_working_set)+
                        " analyzer_private_before="+std::to_string(b.private_commit)+
                        " analyzer_private_after="+std::to_string(a.private_commit)+
                        " process_peak_pagefile="+std::to_string(a.peak_pagefile_usage);
                }
            }
            if(!score.failure_detail.empty())line+=" "+score.failure_detail.substr(0,4096);
            native_trial_diagnostics.push_back(std::move(line));
        }
    }
    void observe(const Evaluation& event,Clock::time_point now) noexcept {
        if((event.kind==EvaluationKind::attempted_complete||
            event.kind==EvaluationKind::attempted_failure)&&start&&now>=*start) {
            const auto elapsed=std::chrono::duration_cast<std::chrono::milliseconds>(
                now-*start).count();
            if(!last_attempt_ms||elapsed>=*last_attempt_ms)last_attempt_ms=elapsed;
        }
        switch(event.kind) {
        case EvaluationKind::attempted_complete:
            ++attempted;
            ++completed;
            if(!first_admissible_ms&&start&&now>=*start&&event.measured&&
               event.measured->native_prediction&&valid_key(*event.measured)&&
               event.measured->native_prediction->independent_m11_ceiling_db_tp&&
               native_prediction_passes_current_m16(*event.measured->native_prediction,
                   *event.measured->native_prediction->independent_m11_ceiling_db_tp))
                first_admissible_ms=std::chrono::duration_cast<std::chrono::milliseconds>(
                    now-*start).count();
            break;
        case EvaluationKind::attempted_failure:++attempted;++failed;break;
        case EvaluationKind::completed_cache_hit:++cache_hits;break;
        case EvaluationKind::preflight_rejected:++evaluator_preflight_rejections;break;
        case EvaluationKind::needs_new_attempt:++budget_refusals;break;
        default:break;
        }
    }
    [[nodiscard]] bool counts_reconciled() const noexcept {
        return attempted<=kMaxRenderAnalyzeAttempts&&
            completed<=attempted&&failed==attempted-completed;
    }
};
struct PreservedNativeSearchEnvironment final {
    const P2NativeProductWorkerScope& owners;
    const OriginalPreparedReferenceNativeFacts& originals;
    const m11_frozen::NativeFixedPopulation& fixed;
    const ProductNativeOnePassSpec& spec;
    const std::string& generation;
    ExactCompletedEvaluationCache& cache;
    double m11_ceiling_db_tp{};
    bool file_lra_policy_attested{};
    NativeFixedPrefixCache* fixed_prefix_cache{};
    NativeOwnedP2EvaluationCounts* owned_p2_counts{};
    NativeSearchPerformance* performance{};
    bool product_recovery_v2{};
    offline::SerialWorker* executor{};
    bool qualify_independent_analyzers{};
    offline::QualificationAnalyzerRuntime* qualification_runtime{};
    offline::QualificationAnalyzerRuntime* candidate_pair_runtime{}; // replay-only, coordinator-owned
};
[[nodiscard]] inline std::optional<ExactExecutionCacheKey>
bind_preserved_native_execution_key(
    ExactExecutionCacheKey key,const M10P2RealNativeProductJob& job,
    const AuthoritativeCostInput& cost)
{
    if(!job.preserves_user_terminal()||job.ticket_identity().empty()||
       key.canonical_current_tuple!=cost.canonical_current_tuple||
       key.topology_evidence_identity!=cost.exact_topology_evidence_identity||
       key.candidate_execution_content.empty())return std::nullopt;
    const auto graph=job.exact_execution_graph_content();
    if(!graph)return std::nullopt;
    ExactCacheBytes content;
    using namespace p2_cache_detail;
    append_exact_field(content,"rgsml.l3.native-preserved-execution/1");
    append_exact_byte_field(content,key.candidate_execution_content);
    append_exact_field(content,job.ticket_identity());
    append_exact_byte_field(content,*graph);
    key.candidate_execution_content=std::move(content);
    return key;
}
// Preparation is deliberately side-effect free with respect to the
// result cache, prefix cache, attempt ledger and performance counters.
// It authenticates the exact typed candidate on the coordinator only.
// No borrowed graph/prefix reference escapes this value.
struct PreparedPreservedNativeEvaluation final {
    M10P2RealNativeProductJob job;
    ExactExecutionCacheKey exact;
    AuthoritativeCostInput cost;
    ProductNativeOnePassSpec spec;
    m05m06_real::SourceIdentity candidate_owner;
    std::optional<P2OriginalRealNativeTriple> original_definitions;
};
[[nodiscard]] inline std::optional<PreparedPreservedNativeEvaluation>
prepare_preserved_native_evaluation(
    const PreservedNativeSearchEnvironment& env,
    const PreservedNativeGraph& graph,std::string ticket,
    ExactExecutionCacheKey key,AuthoritativeCostInput cost,
    bool current_typed_graph_preflight_passed,
    const std::atomic<bool>* cancellation=nullptr)
{
    const auto& owners=env.owners;
    if(!current_typed_graph_preflight_passed||
       !owners.current_qt_product_epoch_and_m09_m11_attested||
       !owners.current_owner.populated()||!owners.current_prepared||
       !owners.frozen_registry||ticket.empty()||env.generation.empty()||
       !std::isfinite(env.m11_ceiling_db_tp)||env.m11_ceiling_db_tp>0.0||
       !original_pair_matches_product_owner(env.originals,owners.current_owner)||
       (cancellation&&cancellation->load(std::memory_order_acquire)))
        return {};
    const auto& fixed=env.fixed;
    const m05m06_real::SourceIdentity fixed_owner{
        fixed.exact_fixed_resource_identity,fixed.exact_fixed_source_generation,true};
    if(!fixed.exact_independent_fixed_and_endpoint_safety_attested||
       fixed.exact_fixed_ticket==ticket||fixed.exact_m07_generation!=env.generation||
       !authentic_product_candidate_identity(fixed_owner,owners.current_owner,
                                            fixed.exact_fixed_ticket))
        return {};
    auto job=M10P2RealNativeProductJob::create_preserving_user_terminal(
        owners.current_owner,owners.current_prepared,owners.frozen_registry,
        owners.frozen_manual,owners.frozen_manual_bindings,graph.linked,graph.bindings,
        ticket,owners.maximum_block_frames,true);
    if(!job||fixed.exact_fixed_graph_content.empty()||
       job.value()->exact_fixed_graph_content()!=
           std::optional<ExactCacheBytes>{fixed.exact_fixed_graph_content})
        return {};
    // A production Fixed carries its original measured definition
    // authority. Rebind to the new ticket before ANY cache lookup.
    // The old callback-only path remains available to nonpublishing
    // research fixtures without a Fixed definition snapshot.
    std::optional<P2OriginalRealNativeTriple> original_definitions;
    if(fixed.original_definition_authority) {
        original_definitions=resolve_original_definitions_from_fixed(
            fixed,env.originals,owners.current_owner,env.generation,ticket);
        if(!original_definitions)return {};
        if(!cost.m08_reporting_requested_domains)return {};
        const auto fixed_targets=m11_frozen::assess_native_fixed_targets(
            fixed,cost.amount,*cost.m08_reporting_requested_domains);
        if(!fixed_targets.valid_current||fixed_targets.all_requested_targets_met)
            return {}; // distinct no-correction owner path
        cost.m08_corrective_mask=fixed_targets.corrective;
        cost.m11_no_correction_full_evidence_attested=false;
        // Candidate stereo safety is remeasured by the scorer. Its
        // policy/owner anchors must be the real independently measured
        // Fixed record, never a second caller-provided set of numbers.
        if(fixed.stereo_safety_required) {
            if(!fixed.measured_stereo_safety||
               !fixed.measured_stereo_safety->exact_current_source_candidate_and_canonical_safety_revision||
               !fixed.measured_stereo_safety->no_forbidden_decorrelation_or_haas)return {};
            cost.native_stereo_raw_safety_required_by_current_owner=true;
            cost.native_stereo_raw_safety=fixed.measured_stereo_safety;
        } else if(cost.native_stereo_raw_safety_required_by_current_owner||cost.native_stereo_raw_safety)
            return {};
    }
    cost.independently_measured_fixed=fixed;
    const auto execution=job.value()->exact_execution_graph_content();
    auto exact=bind_preserved_native_execution_key(std::move(key),*job.value(),cost);
    auto effective_spec=env.spec;
    if(!bind_original_pair_profile_common(effective_spec,env.originals))return {};
    const auto analysis_scope=exact_native_analysis_scope_content(effective_spec);
    if(!exact||!execution||!analysis_scope)return {};
    using namespace p2_cache_detail;
    append_exact_byte_field(exact->candidate_execution_content,*analysis_scope);
    append_exact_field(exact->candidate_execution_content,env.generation);
    append_exact_field(exact->candidate_execution_content,
        std::to_string(std::bit_cast<std::uint64_t>(env.m11_ceiling_db_tp)));
    append_exact_field(exact->candidate_execution_content,
        env.file_lra_policy_attested?"file-lra-attested":"file-lra-unattested");
    append_exact_byte_field(exact->candidate_execution_content,fixed.exact_fixed_graph_content);
    append_exact_byte_field(exact->candidate_execution_content,fixed.exact_definition_authority_content);
    const auto add_bits=[&](double value){
        append_exact_field(exact->candidate_execution_content,
            std::to_string(std::bit_cast<std::uint64_t>(value)));
    };
    add_bits(cost.amount.global);
    for(auto value:cost.amount.domains)add_bits(value);
    append_exact_field(exact->candidate_execution_content,
        std::to_string(cost.amount.independent_amount_revision));
    append_exact_field(exact->candidate_execution_content,
        cost.product_balanced_target_ranking?"balanced-target-ranking/1":"raw-target-ranking");
    for(bool requested:cost.m08_corrective_mask)
        exact->candidate_execution_content.push_back(requested?1U:0U);
    exact->candidate_execution_content.push_back(cost.m08_reporting_requested_domains?1U:0U);
    if(cost.m08_reporting_requested_domains)
        for(bool requested:*cost.m08_reporting_requested_domains)
            exact->candidate_execution_content.push_back(requested?1U:0U);
    append_exact_field(exact->candidate_execution_content,
        std::to_string(cost.active_coordinates.size()));
    for(const auto& c:cost.active_coordinates) {
        add_bits(c.current_u);add_bits(c.immutable_reference_u);add_bits(c.reference_weight_r);
    }
    append_exact_field(exact->candidate_execution_content,std::to_string(cost.active_owned_modules));
    append_exact_field(exact->candidate_execution_content,std::to_string(cost.enabled_artistic_bands));
    const auto candidate_owner=native_product_candidate_identity(owners.current_owner,ticket);
    if(const auto hit=env.cache.find(*exact)) {
        if(!hit->native_prediction||
           !native_prediction_passes_current_m16(*hit->native_prediction,env.m11_ceiling_db_tp)||
           hit->native_prediction->exact_candidate_ticket!=ticket||
           hit->native_prediction->candidate_resource_identity!=candidate_owner.resource_identity||
           hit->native_prediction->candidate_generation!=candidate_owner.generation||
           hit->native_prediction->exact_m07_generation!=env.generation||
           hit->native_prediction->exact_execution_graph_content!=*execution||
           (original_definitions&&
             (!hit->native_prediction->original_definition_authority||
              hit->native_prediction->exact_definition_authority_content!=
                  exact_original_native_definition_content(*original_definitions))))
            return {};
    }
    return PreparedPreservedNativeEvaluation{std::move(*job.value()),
        std::move(*exact),std::move(cost),std::move(effective_spec),
        std::move(candidate_owner),std::move(original_definitions)};
}
// Coordinator-only accounting shared by serial and joined native work.
inline void observe_preserved_native_evaluation(const PreservedNativeSearchEnvironment& env,
    const PreservedNativeGraph& graph,const Evaluation& evaluated)
{
    if(env.performance)env.performance->observe(evaluated,NativeSearchPerformance::Clock::now());
    if(env.owned_p2_counts&&std::any_of(graph.linked.instances().begin(),graph.linked.instances().end(),
        [](const auto& n){return n.active()&&n.module_type_id()=="rgsml.dsp.streaming-true-peak-limiter";})) {
        if(evaluated.kind==EvaluationKind::attempted_complete||
           evaluated.kind==EvaluationKind::attempted_failure)++env.owned_p2_counts->attempted;
        if(evaluated.kind==EvaluationKind::attempted_complete)++env.owned_p2_counts->complete;
        if(evaluated.kind==EvaluationKind::completed_cache_hit)++env.owned_p2_counts->cache_hits;
    }
}
template<class ResolveOriginalTriple>
[[nodiscard]] inline Evaluation evaluate_preserved_native_cached(
    const PreservedNativeSearchEnvironment& env,
    const PreservedNativeGraph& graph,std::string ticket,
    ExactExecutionCacheKey key,AuthoritativeCostInput cost,
    bool current_typed_graph_preflight_passed,bool allow_new,
    ResolveOriginalTriple&& resolve,
    const std::atomic<bool>* cancellation=nullptr)
{
    const auto rejected=[&env](){
        const Evaluation event{EvaluationKind::preflight_rejected,{}};
        if(env.performance)env.performance->observe(event,NativeSearchPerformance::Clock::now());
        return event;
    };
    auto prepared=prepare_preserved_native_evaluation(env,graph,std::move(ticket),
        std::move(key),std::move(cost),current_typed_graph_preflight_passed,cancellation);
    if(!prepared)return rejected();
    const auto& owners=env.owners;
    auto& job=prepared->job;
    auto& exact=prepared->exact;
    auto& effective_spec=prepared->spec;
    auto& candidate_owner=prepared->candidate_owner;
    auto& original_definitions=prepared->original_definitions;
    const auto evaluated=evaluate_with_exact_completed_cache(env.cache,exact,true,allow_new,[&](){
        NativeOnePassTiming timing;
        const auto start=NativeOnePassTiming::Clock::now();
        const auto prefix=env.fixed_prefix_cache?env.fixed_prefix_cache->lookup(job,owners.current_prepared->view()):
            NativeFixedPrefixCache::Selection{};
        const auto prefix_us=NativeOnePassTiming::elapsed(start);
        effective_spec.serial_timing=env.performance?&timing:nullptr;
        effective_spec.qualify_independent_analyzers=env.qualify_independent_analyzers;
        effective_spec.qualification_runtime=env.qualification_runtime;
        effective_spec.retained_prefix_envelope=env.fixed_prefix_cache?
            env.fixed_prefix_cache->resources.charged():offline::ResourceLedger::Envelope{};
        const auto worker_before=env.executor?env.executor->worker_calls():0U;
        const auto score=measure_and_score_m10_p2_full_native_candidate(
            job,std::move(effective_spec),prefix.pre_p2,env.generation,true,std::move(prepared->cost),
            env.m11_ceiling_db_tp,candidate_owner,&env.originals,
            env.file_lra_policy_attested,
            [&](const M10P2FullNativeEvidence& measured)
                ->std::optional<P2OriginalRealNativeTriple> {
                if(original_definitions)return std::move(original_definitions);
                return std::invoke(resolve,measured);
            },cancellation,prefix.fixed,env.executor);
        if(env.performance)env.performance->observe_native_cost(score,&graph,&timing,
            prefix_us,NativeOnePassTiming::elapsed(start),
            env.executor&&env.executor->worker_calls()>worker_before);
        return score.as_exact_cache_evidence();
    });
    observe_preserved_native_evaluation(env,graph,evaluated);
    return evaluated;
}
// A joined pair may only replace TWO mandatory fresh attempts. Cache
// hits, duplicate execution keys, budget/pressure, stale transport and
// incompatible jobs all fall back before dispatch. The prefix cache is
// deliberately not mutated or borrowed here; each lane uses cold PCM.
template<class ResolveOriginalTriple>
[[nodiscard]] inline std::optional<std::array<Evaluation,2>>
evaluate_preserved_native_pair_for_qualification(
    const PreservedNativeSearchEnvironment& env,
    const PreservedNativeGraph& first_graph,PreparedPreservedNativeEvaluation& first,
    const PreservedNativeGraph& second_graph,PreparedPreservedNativeEvaluation& second,
    std::uint32_t remaining_attempts,ResolveOriginalTriple&& resolve,
    const std::atomic<bool>* cancellation)
{
#if defined(_WIN32) && defined(_M_X64)
    if(!env.candidate_pair_runtime||!env.performance||remaining_attempts<2||
       std::thread::hardware_concurrency()<2||
       !env.spec.playback_admission||!env.spec.playback_admission->allows()||
       !first.original_definitions||!second.original_definitions||
       first.exact.candidate_execution_content==second.exact.candidate_execution_content||
       classify_exact_completed_attempt(env.cache,first.exact,true,true)||
       classify_exact_completed_attempt(env.cache,second.exact,true,true)||
       (cancellation&&cancellation->load(std::memory_order_acquire)))return {};
    const auto view=env.owners.current_prepared->view();
    const auto envelope=offline::candidate_pair_qualification_envelope(
        static_cast<std::uint64_t>(view.frame_count().value()),view.format().channel_count());
    const auto raw_sample=offline::current_resource_sample(env.spec.playback_admission->allows());
    const auto retained=env.fixed_prefix_cache?env.fixed_prefix_cache->resources.charged():
        offline::ResourceLedger::Envelope{};
    const auto sample=raw_sample?offline::with_retained_envelope(*raw_sample,retained):std::nullopt;
    // Lease outlives both PCM receipts and coordinator scoring. No
    // analyzer companion is active while candidate lanes are running.
    offline::QualificationAnalyzerRuntime::Lease lease;
    if(!envelope||!sample||!lease.acquire(*env.candidate_pair_runtime,*envelope,*sample,
        offline::ResourceLedger::Clock::now())||!env.spec.playback_admission->allows())return {};
    auto first_spec=first.spec,second_spec=second.spec;
    first_spec.serial_timing=nullptr;second_spec.serial_timing=nullptr;
    first_spec.qualify_independent_analyzers=false;second_spec.qualify_independent_analyzers=false;
    first_spec.qualification_runtime=nullptr;second_spec.qualification_runtime=nullptr;
    auto pair=measure_distinct_native_trial_pair_for_qualification(*lease.executor(),
        first.job,second.job,std::move(first_spec),std::move(second_spec),cancellation);
    if(!pair)return {}; // no dispatch (validated by pair preflight)
    auto& perf=*env.performance;
    ++perf.candidate_pairs;
    perf.candidate_pair_attempts+=2;
    if(pair->dedicated&&pair->overlap_us>0)++perf.candidate_pair_overlaps;
    perf.candidate_pair_overlap_us+=pair->overlap_us;
    if(const auto memory=offline::observe_process_memory()){
        ++perf.candidate_pair_memory_samples;
        perf.candidate_pair_peak_ws=std::max(perf.candidate_pair_peak_ws,memory->peak_working_set);
        perf.candidate_pair_peak_pagefile=std::max(perf.candidate_pair_peak_pagefile,memory->peak_pagefile_usage);
    }
    const auto retire=[&](std::size_t lane,PreparedPreservedNativeEvaluation& prepared,
        const PreservedNativeGraph& graph,NativeTrialMeasurementReceipt& receipt,
        const NativeOnePassTiming& timing,std::int64_t elapsed,bool dedicated) {
        // The joined PCM never enters scoring on the candidate worker.
        // Even a cancelled or invalid joined receipt consumes an attempt.
        const auto score=measure_and_score_m10_p2_full_native_candidate(
            prepared.job,std::move(prepared.spec),nullptr,env.generation,true,
            std::move(prepared.cost),env.m11_ceiling_db_tp,prepared.candidate_owner,
            &env.originals,env.file_lra_policy_attested,
            [&](const M10P2FullNativeEvidence& measured)->std::optional<P2OriginalRealNativeTriple>{
                if(prepared.original_definitions)return std::move(prepared.original_definitions);
                return std::invoke(resolve,lane,measured);
            },cancellation,nullptr,nullptr,&receipt);
        perf.observe_native_cost(score,&graph,&timing,0,elapsed,dedicated);
        auto event=retire_exact_completed_attempt(env.cache,prepared.exact,score.as_exact_cache_evidence());
        observe_preserved_native_evaluation(env,graph,event);
        return event;
    };
    // Explicit statements, never unspecified argument evaluation order.
    auto left=retire(0,first,first_graph,*pair->first,pair->first_timing,pair->first_elapsed_us,false);
    auto right=retire(1,second,second_graph,*pair->second,pair->second_timing,pair->second_elapsed_us,pair->dedicated);
    return std::array<Evaluation,2>{std::move(left),std::move(right)};
#else
    (void)env;(void)first_graph;(void)first;(void)second_graph;(void)second;
    (void)remaining_attempts;(void)resolve;(void)cancellation;
    return {};
#endif
}
} // namespace rgsml::app::l3_automatch::m10_frozen
