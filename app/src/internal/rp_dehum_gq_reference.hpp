#pragma once
#include "../../../analysis/src/internal/dehum_he1_reference.hpp"
#include "../../../dsp/src/internal/dehum_reference_orchestration.hpp"
#include "../../../dsp/src/internal/dehum_reference_kernel.hpp"
#include "offline_batch_executor.hpp"
#include <functional>
#include <limits>
#include "rp_native_pcm_digest.hpp"

namespace rgsml::app::internal {
// Private synchronous composition only. No H1 trigger, owner authority,
// policy, authenticated tap, bound provider, worker pool or publication.
[[nodiscard]] inline std::optional<dsp::internal::DehumReferenceIntegratedSearch>
dehum_gq_reference_search(
    std::span<const std::span<const double>> input,
    std::span<const analysis::internal::DehumHE1Support> supports,
    std::uint64_t fs,std::span<const double> frequencies,
    std::span<const std::span<const double>> explicit_radii,
    std::size_t set_cardinality,
    std::span<const dsp::internal::DehumReferenceBranch> branches,
    dsp::internal::DehumReferenceWorkCounts caps,
    const std::atomic<bool>* cancellation=nullptr)
{
    using namespace dsp::internal;
    const auto stopped=[cancellation]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    if(stopped()||(input.size()!=1&&input.size()!=2)||supports.empty()||
       explicit_radii.size()%input.size()!=0||explicit_radii.size()/input.size()!=supports.size()||
       input.front().empty()||input.front().size()>static_cast<std::uint64_t>((std::numeric_limits<std::int64_t>::max)())||
       branches.empty()||set_cardinality==0)return {};
    DehumReferenceSearchBudget budget{caps,{}};
    if(!budget.charge({}))return {};
    const auto layout=input.size()==1?audio::ChannelLayout::MONO_C:audio::ChannelLayout::STEREO_LR;
    const auto frames=static_cast<std::int64_t>(input.front().size());
    // Refuse malformed unused branch/radius inputs before scan.
    for(const auto& b:branches){
        if(stopped()||b.divisions==0||!dehum_reference_configuration_valid(fs,layout,
            frames,b.options,b.routes,b.scopes,b.section_cap,caps[5],cancellation))return {};
        if(b.harmonic){
            const auto& hh=*b.harmonic;
            if(hh.indices.empty()||!dehum_frequency_band_valid(hh.fundamental,{fs,2}))return {};
            for(std::size_t i=0;i<hh.indices.size();++i)
                if(stopped()||hh.indices[i]==0||(i!=0&&hh.indices[i]<=hh.indices[i-1]))return {};
        }
    }
    for(const auto radii:explicit_radii){
        if(stopped()||radii.size()!=frequencies.size())return {};
        for(double r:radii)if(stopped()||!std::isfinite(r)||r<0.)return {};
    }
    const auto scan=analysis::internal::dehum_he1_scan(input,supports,fs,frequencies,caps[0],cancellation);
    if(!scan||stopped()||scan->series.size()!=explicit_radii.size()||
       !budget.charge({scan->terms,0,0,0,0,0,0}))return {};
    try{
        std::vector<DehumReferenceSeriesInput> rows;
        rows.reserve(scan->series.size());
        for(std::size_t i=0;i<scan->series.size();++i){
            if(stopped())return {};
            const auto& row=scan->series[i];
            if(row.support_ordinal!=i/input.size()||row.channel!=i%input.size())return {};
            rows.push_back({row.amplitudes,explicit_radii[i]});
        }
        auto he=dehum_reference_compose_he2(frequencies,rows,supports.size(),input.size(),fs,
            set_cardinality,budget,cancellation);
        if(!he||stopped())return {};
        auto result=dehum_reference_compose_gh(std::move(*he),branches,fs,layout,frames,cancellation);
        if(stopped())return {};
        return result;
    }catch(...){return {};}
}

// Private GQ2 nominal study: evaluate all reserved plans on the same
// immutable complete native tap. Each buffer is discarded after its
// descriptive comparison. No numerical enclosure, certificate, eligibility,
// publication, or actual host resource admission is implied.
struct DehumGQNominalRecord final {
    std::size_t ordinal;
    double score;
};
struct DehumGQNominalStudy final {
    std::vector<DehumGQNominalRecord> records;
    std::vector<dsp::internal::DehumReferenceComparison> unknown_receipts;
    std::optional<std::size_t> nominal_best;
};
[[nodiscard]] inline std::optional<DehumGQNominalStudy>
dehum_gq_reference_nominal_study(
    const dsp::internal::DehumReferenceIntegratedSearch& search,
    std::span<const std::span<const double>> input,
    std::span<const std::span<const double>> supplied_hum,
    std::uint64_t fs,double radius,std::size_t sample_comparison_cap,
    const std::atomic<bool>* cancellation=nullptr)
{
    using namespace dsp::internal;
    const auto stopped=[cancellation]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    if(stopped()||(input.size()!=1&&input.size()!=2)||supplied_hum.size()!=input.size()||
       input.front().empty()||!std::isfinite(radius)||radius<0.||sample_comparison_cap==0||
       !dehum_reference_technical_frequency_band(fs))return {};
    const auto frames=input.front().size();
    if(frames>static_cast<std::uint64_t>((std::numeric_limits<std::int64_t>::max)())||
       frames>sample_comparison_cap/input.size())return {};
    const auto per_plan=frames*input.size();
    if(search.plans.size()>sample_comparison_cap/per_plan)return {};
    auto budget=search.budget;
    if(!budget.charge({})||budget.used[5]!=search.plans.size()||
       budget.used[6]!=search.plans.size())return {};
    const auto n=static_cast<std::int64_t>(frames);
    const auto layout=input.size()==1?audio::ChannelLayout::MONO_C:audio::ChannelLayout::STEREO_LR;
    for(std::size_t i=0;i<search.plans.size();++i){
        if(stopped())return {};
        const auto& p=search.plans[i];
        if(p.ordinal!=i||p.plan.sections.empty()||p.plan.region.source_frames!=n||
           !dehum_t1_geometry_valid(p.plan.region)||
           !dehum_p1_p3_structurally_valid(p.plan.routing,p.plan.sections,static_cast<double>(fs),layout))return {};
    }
    for(std::size_t ch=0;ch<input.size();++ch){
        if(input[ch].size()!=frames||supplied_hum[ch].size()!=frames)return {};
        for(std::size_t i=0;i<frames;++i)
            if(stopped()||!std::isfinite(input[ch][i])||!std::isfinite(supplied_hum[ch][i]))return {};
    }
    try{
        DehumGQNominalStudy out;
        out.records.reserve(search.plans.size());
        out.unknown_receipts.reserve(search.plans.size());
        double best=0.;
        for(const auto& item:search.plans){
            if(stopped())return {};
            const auto& plan=item.plan;
            const auto y=dehum_reference_crop(input,static_cast<double>(fs),plan.routing,
                plan.sections,plan.region,0,n,cancellation);
            if(!y||y->size()!=input.size())return {};
            double norm_sq=0.,dot=0.;
            for(std::size_t ch=0;ch<input.size();++ch){
                if((*y)[ch].size()!=frames)return {};
                for(std::size_t i=0;i<frames;++i){
                    if(stopped())return {};
                    const double delta=(*y)[ch][i]-input[ch][i];
                    norm_sq+=delta*delta;
                    dot+=supplied_hum[ch][i]*delta;
                }
            }
            const double score=norm_sq+2.*dot+2.*radius*std::sqrt(norm_sq);
            if(!std::isfinite(norm_sq)||!std::isfinite(dot)||!std::isfinite(score))return {};
            out.records.push_back({item.ordinal,score});
            out.unknown_receipts.push_back({item.ordinal,{},{},{},{}});
            if(score<best){best=score;out.nominal_best=item.ordinal;}
        }
        if(stopped())return {};
        return out;
    }catch(...){return {};}
}

// Private GQ2 complete conditional evaluation. The gate provider is
// explicitly supplied by the study caller and receives the actual
// full-origin pair, never a nominal score. It cannot grant host or PO
// authority. No fallback policy, early winner or implicit pruning.
struct DehumGQStudyGates final {
    std::optional<bool> technical,spectral,local;
};
struct DehumGQStudyPremises final {
    bool exact_study_binding,complete,current,policy_present,independent_bound;
};
struct DehumGQConditionalStudy final {
    std::vector<dsp::internal::DehumReferenceComparison> receipts;
    dsp::internal::DehumReferenceSelection selection;
    std::size_t evaluated_samples;
    std::vector<offline::BatchReceipt> batches;
    std::uint64_t native_rate;
    std::size_t frames,channels;
    RpNativePcmDigest input_digest;
    std::vector<RpNativePcmDigest> candidate_digests;
};
// Caller owns the existing executor and must have independently admitted
// scratch for every requested lane. Explicit study premise only, not a
// ResourceLedger lease. The gate callback must be reentrant, read-only
// with respect to the tap and deterministic for a particular ordinal.
struct DehumGQStudyDispatch final {
    offline::OfflineBatchExecutor& executor;
    offline::BatchControls controls;
    std::size_t admitted_lanes;
    bool independent_scratch_admission,parallel_safe_gates;
};
template<class GateProvider>
[[nodiscard]] inline std::optional<DehumGQConditionalStudy>
dehum_gq_reference_conditional_study(
    const dsp::internal::DehumReferenceIntegratedSearch& search,
    std::span<const std::span<const double>> input,
    std::span<const std::span<const double>> supplied_hum,
    std::uint64_t fs,double radius,std::size_t sample_comparison_cap,
    const DehumGQStudyPremises& premises,GateProvider&& gates,
    const std::atomic<bool>* cancellation=nullptr,const DehumGQStudyDispatch* dispatch=nullptr)
{
    using namespace dsp::internal;
    if(dispatch&&(!dispatch->independent_scratch_admission||!dispatch->parallel_safe_gates||
       !offline::valid_profile(dispatch->controls.worker_profile)||
       dispatch->admitted_lanes==0||
       dispatch->admitted_lanes>offline::OfflineBatchExecutor::max_lanes||
       dispatch->admitted_lanes>offline::profile_lane_cap(dispatch->controls.worker_profile)||
       dispatch->controls.cancellation!=cancellation||
       !dispatch->controls.require_idle||!dispatch->controls.allows_companion()))return {};
    const auto stopped=[cancellation,dispatch]{
        return (cancellation&&cancellation->load(std::memory_order_acquire))||
            (dispatch&&!dispatch->controls.allows_companion());
    };
    if(stopped()||!premises.exact_study_binding||!premises.complete||!premises.current||
       !premises.policy_present||(input.size()!=1&&input.size()!=2)||
       supplied_hum.size()!=input.size()||input.front().empty()||
       !std::isfinite(radius)||radius<0.||sample_comparison_cap==0||
       !dehum_reference_technical_frequency_band(fs))return {};
    const auto frames=input.front().size();
    if(frames>static_cast<std::uint64_t>((std::numeric_limits<std::int64_t>::max)())||
       frames>sample_comparison_cap/input.size())return {};
    const auto per_plan=frames*input.size();
    if(search.plans.size()>sample_comparison_cap/per_plan)return {};
    auto budget=search.budget;
    if(!budget.charge({})||budget.used[5]!=search.plans.size()||
       budget.used[6]!=search.plans.size())return {};
    const auto n=static_cast<std::int64_t>(frames);
    const auto layout=input.size()==1?audio::ChannelLayout::MONO_C:audio::ChannelLayout::STEREO_LR;
    for(std::size_t i=0;i<search.plans.size();++i){
        if(stopped())return {};
        const auto& p=search.plans[i];
        if(p.ordinal!=i||p.plan.sections.empty()||p.plan.region.source_frames!=n||
           !dehum_t1_geometry_valid(p.plan.region)||
           !dehum_p1_p3_structurally_valid(p.plan.routing,p.plan.sections,static_cast<double>(fs),layout))return {};
    }
    // Validate even an empty search before issuing a no-candidate result.
    for(std::size_t ch=0;ch<input.size();++ch){
        if(input[ch].size()!=frames||supplied_hum[ch].size()!=frames)return {};
        for(std::size_t i=0;i<frames;++i)
            if(stopped()||!std::isfinite(input[ch][i])||!std::isfinite(supplied_hum[ch][i]))return {};
    }
    try{
        const auto input_digest=rp_native_planar_pcm_sha256_v1(input,cancellation);
        if(!input_digest||stopped())return {};
        DehumGQConditionalStudy out{{},{},0,{},fs,frames,input.size(),*input_digest,{}};
        out.receipts.reserve(search.plans.size());
        out.candidate_digests.reserve(search.plans.size());
        struct Evaluated final {
            DehumReferenceComparison receipt;
            RpNativePcmDigest digest;
        };
        const auto evaluate=[&](const DehumReferenceIntegratedPlan& item)
            ->std::optional<Evaluated>{
            if(stopped())return {};
            const auto& plan=item.plan;
            const auto y=dehum_reference_crop(input,static_cast<double>(fs),plan.routing,
                plan.sections,plan.region,0,n,cancellation);
            if(!y||stopped()||y->size()!=input.size())return {};
            std::array<std::span<const double>,2> views{};
            for(std::size_t ch=0;ch<input.size();++ch){
                if((*y)[ch].size()!=frames)return {};
                views[ch]=std::span<const double>((*y)[ch]);
            }
            const auto pair=std::span<const std::span<const double>>(views).first(input.size());
            const std::optional<DehumGQStudyGates> evaluated=gates(item,input,pair);
            if(!evaluated||stopped())return {};
            // Verified here only in the sense of a local successful
            // full-origin render. This is not a host binding receipt.
            const DehumReferenceReceiptPremises p{premises.exact_study_binding,
                premises.complete,premises.current,true,premises.independent_bound,
                evaluated->technical,evaluated->spectral,evaluated->local};
            const auto receipt=dehum_reference_pair_receipt(item.ordinal,input,pair,supplied_hum,
                radius,per_plan,p,cancellation);
            if(!receipt||stopped())return {};
            const auto digest=rp_native_planar_pcm_sha256_v1(pair,cancellation);
            if(!digest||stopped())return {};
            return Evaluated{*receipt,*digest};
        };
        const auto accept=[&](const std::optional<Evaluated>& evaluated)->bool{
            if(!evaluated||stopped()||evaluated->receipt.ordinal!=out.receipts.size())return false;
            out.receipts.push_back(evaluated->receipt);
            out.candidate_digests.push_back(evaluated->digest);
            out.evaluated_samples+=per_plan;
            return true;
        };
        if(!dispatch){
            for(const auto& item:search.plans)
                if(!accept(evaluate(item)))return {};
        }else{
            // Same executor and caller-admitted lane ceiling for every
            // batch. No inner dispatch; each job owns its full-origin
            // rendering state. Canonical reduction only after drain.
            for(std::size_t begin=0;begin<search.plans.size();){
                if(stopped())return {};
                const auto width=std::min(dispatch->admitted_lanes,search.plans.size()-begin);
                using Result=std::optional<Evaluated>;
                std::vector<std::function<Result()>> jobs;
                jobs.reserve(width);
                for(std::size_t i=0;i<width;++i)
                    jobs.emplace_back([&,ordinal=begin+i]{return evaluate(search.plans[ordinal]);});
                offline::BatchReceipt batch;
                const auto results=dispatch->executor.execute_with_controls(jobs,dispatch->controls,&batch);
                if(stopped()||results.size()!=width||batch.jobs!=width||!batch.reconciled())return {};
                for(const auto& receipt:results)if(!accept(receipt))return {};
                out.batches.push_back(batch);
                begin+=width;
            }
        }
        const auto selected=dehum_reference_reconcile_receipts(search,out.receipts,
            premises.exact_study_binding,premises.complete,premises.policy_present,premises.current,cancellation);
        if(!selected||stopped()||out.evaluated_samples!=search.plans.size()*per_plan||
           out.candidate_digests.size()!=out.receipts.size())return {};
        out.selection=*selected;
        return out;
    }catch(...){return {};}
}

// Private rematerialization only. Both native sample identities must
// match the complete recorded GQ2 study, including exact geometry.
// The caller supplies the original retained search and independent
// permission to render, and must admit memory before this call.
// Matching hashes establish PCM identity, not causal evidence,
// hard-gate policy, review authority, consent or stage publication.
[[nodiscard]] inline std::optional<std::vector<std::vector<double>>>
dehum_gq_reference_rematerialize(
    const dsp::internal::DehumReferenceIntegratedSearch& search,
    const DehumGQConditionalStudy& study,std::size_t ordinal,
    std::span<const std::span<const double>> input,std::uint64_t fs,
    bool exact_current_study_binding,bool private_render_authorized,
    std::size_t sample_cap,const std::atomic<bool>* cancellation=nullptr)
{
    using namespace dsp::internal;
    const auto stopped=[cancellation]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    if(stopped()||!exact_current_study_binding||!private_render_authorized||
       (input.size()!=1&&input.size()!=2)||input.front().empty()||
       study.native_rate!=fs||study.channels!=input.size()||study.frames!=input.front().size()||
       !dehum_reference_technical_frequency_band(fs)||study.frames>sample_cap/input.size()||
       study.frames>static_cast<std::uint64_t>((std::numeric_limits<std::int64_t>::max)())||
       study.receipts.size()!=search.plans.size()||
       study.candidate_digests.size()!=search.plans.size()||ordinal>=search.plans.size())return {};
    const auto per_plan=study.frames*study.channels;
    if(search.plans.size()>(std::numeric_limits<std::size_t>::max)()/per_plan||
       study.evaluated_samples!=search.plans.size()*per_plan)return {};
    const auto selected=dehum_reference_reconcile_receipts(search,study.receipts,
        true,true,true,true,cancellation);
    if(!selected||stopped()||selected->winner_ordinal!=study.selection.winner_ordinal||
       selected->unresolved!=study.selection.unresolved)return {};
    for(std::size_t i=0;i<study.receipts.size();++i)
        if(stopped()||study.receipts[i].ordinal!=i)return {};
    const auto input_digest=rp_native_planar_pcm_sha256_v1(input,cancellation);
    if(!input_digest||stopped()||*input_digest!=study.input_digest)return {};
    const auto& plan=search.plans[ordinal].plan;
    const auto n=static_cast<std::int64_t>(study.frames);
    if(plan.region.source_frames!=n||plan.sections.empty())return {};
    auto candidate=dehum_reference_crop(input,static_cast<double>(fs),plan.routing,
        plan.sections,plan.region,0,n,cancellation);
    if(!candidate||stopped()||candidate->size()!=study.channels)return {};
    std::array<std::span<const double>,2> planes{};
    for(std::size_t ch=0;ch<study.channels;++ch){
        if((*candidate)[ch].size()!=study.frames)return {};
        planes[ch]=(*candidate)[ch];
    }
    const auto digest=rp_native_planar_pcm_sha256_v1(
        std::span<const std::span<const double>>(planes).first(study.channels),cancellation);
    if(!digest||stopped()||*digest!=study.candidate_digests[ordinal])return {};
    return candidate;
}
}
