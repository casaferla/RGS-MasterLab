#pragma once
#include "rp_raw_dc_owner_request.hpp"
#include "rp_pcm_lifetime_tracker.hpp"
#include "offline_batch_executor.hpp"
#include "rp_changed_coverage.hpp"
#include "rp_native_pcm_digest.hpp"
#include "rp_dc_o2_pair_readback.hpp"
#include <functional>
#include <chrono>
#include "../audition_source_selector.hpp"
#include <rgsml/dsp/dc_correction.hpp>
#include <bit>
#include <cmath>

namespace rgsml::app::internal {
// Development candidate only: explicit offsets, no measurement-to-offset
// mapping, no user consent or PREPARED publication. A real caller must
// establish authorization independently before dispatching a repair.
class RpDcCorrectionCandidate final {
public:
    using Selector=AuditionSourceSelector;
    using Fanout=platform::windows::internal::M18OwnerMutationFanout;
    using Request=dsp::RawDcObservationRequest;
    using R=core::Result<RpDcCorrectionCandidate>;
    [[nodiscard]] static R capture(const Selector& selector,const SourceSelectionViewModel& source,
        const Fanout& fanout,std::uint64_t revision,
        const dsp::DcCorrectionParameters& parameters,core::FrameRange scope)
    {
        if(QThread::currentThread()!=selector.thread()||QThread::currentThread()!=source.thread())
            return R::failure(core::Error{core::ErrorCode::InvalidState,"RP_DC_CANDIDATE_WRONG_OWNER"});
        const auto request=capture_raw_dc_product_request(source,fanout,revision,scope);
        const auto raw=selector.raw_source_snapshot();
        const auto prepared=selector.prepared_realization_snapshot();
        if(!request||!raw||!raw->pcm||!prepared||
           !raw->resource.same_resource_identity(request.value()->resource)||
           raw->pcm->view().format()!=request.value()->native_format||
           raw->pcm->view().absolute_range()!=request.value()->source_range||
           prepared->view().format()!=request.value()->native_format||
           prepared->view().absolute_range()!=request.value()->source_range||
           parameters.layout()!=request.value()->native_format.channel_layout())
            return R::failure(core::Error{core::ErrorCode::InvalidState,"RP_DC_CANDIDATE_CAPTURE_REFUSED"});
        return R::success(RpDcCorrectionCandidate{*raw,prepared,*request.value(),parameters});
    }
    // Prospective O2 input: no selection/crop or measured-mean conversion.
    // Native callers supply explicit typed offsets; this capture grants
    // neither permission to render nor consent to install.
    [[nodiscard]] static R capture_full_tap_explicit(const Selector& selector,
        const SourceSelectionViewModel& source,const Fanout& fanout,std::uint64_t revision,
        const dsp::DcCorrectionParameters& parameters,bool explicitChoice){
        if(!explicitChoice)return R::failure(core::Error{core::ErrorCode::InvalidState,
            "RP_DC_FULL_TAP_EXPLICIT_CHOICE_REQUIRED"});
        const auto request=capture_raw_dc_product_request(source,fanout,revision);
        if(!request)return R::failure(*request.error());
        return capture(selector,source,fanout,revision,parameters,request.value()->source_range);
    }
    [[nodiscard]] Selector::RawAllocationRequest allocation_request()const {
        return {raw_.resource,raw_.selector_source_epoch,request_.native_format,
            raw_.pcm->view().frame_count(),RpPcmPhase::before_prepared_replacement,0};
    }
    struct PhaseTimings final {
        using Duration=std::chrono::steady_clock::duration;
        Duration predecessor_verify{},materialize{},sample_verify{},observe{},digest{},carrier{};
    };
    class Materialization final {
    public:
        [[nodiscard]] const std::shared_ptr<const audio::AudioBuffer>& pcm()const noexcept{return pcm_;}
        // Candidate only; no selector/ProjectSession mutation authority.
        [[nodiscard]] const std::shared_ptr<const render::RenderResult>& prepared_candidate()const noexcept{return prepared_;}
        [[nodiscard]] const std::array<std::uint64_t,2>& changed_samples()const noexcept{return changed_;}
        [[nodiscard]] const std::array<RpChangedCoverage,2>& changed_coverage()const noexcept{return coverage_;}
        [[nodiscard]] const dsp::DcMeanObservation& before()const noexcept{return before_;}
        [[nodiscard]] const dsp::DcMeanObservation& after()const noexcept{return after_;}
        [[nodiscard]] const PhaseTimings& timings()const noexcept{return timings_;}
        [[nodiscard]] const QString& raw_digest()const noexcept{return rawDigest_;}
        [[nodiscard]] const QString& prepared_digest()const noexcept{return preparedDigest_;}
        [[nodiscard]] bool full_native_tap()const noexcept{return request_.analysis_range==request_.source_range;}
        [[nodiscard]] const std::optional<RpDcO2PairReadback>& full_tap_readback()const noexcept{return fullTapReadback_;}
        [[nodiscard]] core::FrameRange scope()const noexcept{return request_.analysis_range;}
        [[nodiscard]] const dsp::DcCorrectionParameters& parameters()const noexcept{return parameters_;}
        [[nodiscard]] std::uint64_t revision()const noexcept{return request_.request_revision;}
        [[nodiscard]] std::uint64_t owner_epoch()const noexcept{return request_.owner_epoch;}
        [[nodiscard]] std::uint64_t source_generation()const noexcept{return request_.source_generation;}
    private:
        friend class RpDcCorrectionCandidate;
        Materialization(Selector::RawSourceSnapshot raw,std::shared_ptr<const render::RenderResult> predecessor,
            Request request,dsp::DcCorrectionParameters parameters,std::shared_ptr<const render::RenderResult> prepared,
            std::array<std::uint64_t,2> changed,dsp::DcMeanObservation before,dsp::DcMeanObservation after,
            PhaseTimings timings,std::array<RpChangedCoverage,2> coverage,
            QString rawDigest,QString preparedDigest,std::optional<RpDcO2PairReadback> fullTapReadback)
            :raw_(std::move(raw)),predecessor_(std::move(predecessor)),request_(std::move(request)),
             parameters_(parameters),prepared_(std::move(prepared)),
             pcm_(prepared_,&prepared_->buffer()),changed_(changed),before_(before),after_(after),
             timings_(timings),coverage_(std::move(coverage)),
             rawDigest_(std::move(rawDigest)),preparedDigest_(std::move(preparedDigest)),
             fullTapReadback_(std::move(fullTapReadback)){}
        Selector::RawSourceSnapshot raw_;
        std::shared_ptr<const render::RenderResult> predecessor_;
        Request request_;
        dsp::DcCorrectionParameters parameters_;
        std::shared_ptr<const render::RenderResult> prepared_;
        std::shared_ptr<const audio::AudioBuffer> pcm_;
        std::array<std::uint64_t,2> changed_;
        dsp::DcMeanObservation before_,after_;
        PhaseTimings timings_;
        std::array<RpChangedCoverage,2> coverage_;
        QString rawDigest_,preparedDigest_;
        std::optional<RpDcO2PairReadback> fullTapReadback_;
    };
    // Worker uses only captured immutable values. The caller must acquire
    // the corresponding lease from the owner coordinator BEFORE this call.
    // Optional reuse of AM-PAR's generic executor for two independent,
    // already-admitted read-only verification scans. The caller must own
    // this executor on its offline coordinator thread, reserve all batch
    // overhead and choose controls before dispatch. No second PCM is
    // allocated by the verification batch. Default remains serial.
    [[nodiscard]] core::Result<Materialization> materialize(const RpPcmLease& lease,
        core::FrameCount block,offline::OfflineBatchExecutor* verification_executor=nullptr,
        const offline::BatchControls& controls={},offline::BatchReceipt* receipt=nullptr)const {
        if(receipt)*receipt={};
        using Out=core::Result<Materialization>;
        const auto fail=[](const char* reason){return Out::failure(core::Error{
            core::ErrorCode::InvalidState,reason});};
        if(!lease)return fail("RP_DC_CANDIDATE_LEASE_REQUIRED");
        if(controls.cancelled())return fail("RP_DC_CANDIDATE_CANCELLED");
        using Clock=std::chrono::steady_clock;
        PhaseTimings timings{};
        const auto begin=Clock::now();
        const auto input=raw_.pcm->view();
        // This vertical slice always derives its correction from RAW.
        // Never overwrite an earlier repair by treating a changed
        // PREPARED predecessor as an empty chain. Future stage-aware
        // plans will use an explicit stage-input identity instead.
        const auto prior=predecessor_->view();
        for(std::size_t channel=0;channel<input.format().channel_count();++channel){
            const auto x=input.channel(channel),y=prior.channel(channel);
            if(!x||!y||x.value()->size()!=y.value()->size())
                return fail("RP_DC_PREDECESSOR_GEOMETRY");
            for(std::size_t i=0;i<x.value()->size();++i){
                if((i%4096U)==0U&&controls.cancelled())
                    return fail("RP_DC_CANDIDATE_CANCELLED");
                if(std::bit_cast<std::uint64_t>((*x.value())[i])!=
                   std::bit_cast<std::uint64_t>((*y.value())[i]))
                    return fail("RP_DC_PREDECESSOR_ALREADY_REPAIRED");
            }
        }
        const auto preflight=Clock::now();
        timings.predecessor_verify=preflight-begin;
        if(controls.cancelled())return fail("RP_DC_CANDIDATE_CANCELLED");
        auto output=dsp::materialize_stored_dc_window_cancellable(parameters_,request_.analysis_range,
            input,request_.source_range,request_.source_range,block,controls.cancellation);
        if(!output)return Out::failure(*output.error());
        const auto decoded=Clock::now();
        timings.materialize=decoded-preflight;
        if(controls.cancelled())return fail("RP_DC_CANDIDATE_CANCELLED");
        const auto view=output.value()->view();
        std::array<std::uint64_t,2> changed{};
        std::array<RpChangedCoverage,2> coverage;
        std::optional<RpDcO2PairReadback> fullTapReadback;
        if(request_.analysis_range==request_.source_range)fullTapReadback.emplace();
        for(std::size_t channel=0;channel<input.format().channel_count();++channel){
            const auto x=input.channel(channel),y=view.channel(channel);
            if(!x||!y||x.value()->size()!=y.value()->size())return fail("RP_DC_CANDIDATE_GEOMETRY");
            const auto offset=parameters_.stored_offset(channel);
            for(std::size_t i=0;i<x.value()->size();++i){
                // Bound cancellation checks without changing the PCM
                // subtraction or numerical verification order.
                if((i%4096U)==0U&&controls.cancelled())return fail("RP_DC_CANDIDATE_CANCELLED");
                const auto n=static_cast<std::int64_t>(i);
                const auto original=(*x.value())[i],actual=(*y.value())[i];
                const auto expected=offset!=0.0&&n>=request_.analysis_range.begin().value()&&
                    n<request_.analysis_range.end().value()?original-offset:original;
                if(!std::isfinite(actual)||std::bit_cast<std::uint64_t>(expected)!=
                    std::bit_cast<std::uint64_t>(actual))return fail("RP_DC_CANDIDATE_NUMERICAL_VERIFY_FAILED");
                if(fullTapReadback&&!fullTapReadback->record(channel,original,actual))
                    return fail("RP_DC_FULL_TAP_READBACK_INVALID");
                if(std::bit_cast<std::uint64_t>(original)!=std::bit_cast<std::uint64_t>(actual)){
                    ++changed[channel];
                    coverage[channel].append_changed(n);
                }
            }
        }
        if(fullTapReadback&&!fullTapReadback->complete(input.format().channel_count(),
            static_cast<std::uint64_t>(input.frame_count().value())))return fail("RP_DC_FULL_TAP_READBACK_INCOMPLETE");
        const auto verified=Clock::now();
        timings.sample_verify=verified-decoded;
        if(controls.cancelled())return fail("RP_DC_CANDIDATE_CANCELLED");
        using Observation=core::Result<dsp::DcMeanObservation>;
        const auto measure=[this,&controls](audio::AudioBufferView signal){
            return dsp::observe_dc_mean_cancellable(signal,request_.source_range,request_.analysis_range,controls.cancellation);
        };
        offline::BatchReceipt observed{};
        auto observations=[&]()->std::optional<std::pair<Observation,Observation>>{
            if(!verification_executor){
                auto before=measure(input);
                if(controls.cancelled())return {};
                return std::pair<Observation,Observation>{std::move(before),measure(view)};
            }
            // Both views remain immutable and alive until the synchronous
            // batch drains. Each measurement preserves its own reduction
            // order; there is no split or reassociation of the DC sum.
            std::vector<std::function<Observation()>> jobs;
            jobs.emplace_back([&]{return measure(input);});
            jobs.emplace_back([&]{return measure(view);});
            try{
                auto ordered=verification_executor->execute_with_controls(jobs,controls,&observed);
                return std::pair<Observation,Observation>{std::move(ordered[0]),std::move(ordered[1])};
            }catch(const offline::BatchCancelled&){return {};}
        }();
        const auto observedAt=Clock::now();
        timings.observe=observedAt-verified;
        if(!observations||controls.cancelled())return fail("RP_DC_CANDIDATE_CANCELLED");
        if(!observations->first||!observations->second)return fail("RP_DC_CANDIDATE_OBSERVATION_FAILED");
        auto rawDigest=rp_native_pcm_sha256_v1(input,controls.cancellation);
        auto preparedDigest=rp_native_pcm_sha256_v1(view,controls.cancellation);
        if(rawDigest.isEmpty()||preparedDigest.isEmpty()||controls.cancelled())
            return fail("RP_DC_CANDIDATE_DIGEST_UNAVAILABLE");
        const auto hashedAt=Clock::now();
        timings.digest=hashedAt-observedAt;
        auto carrier=render::RenderResult::wrap_native_prepared_candidate(
            std::move(*output.value()),request_.native_format,request_.source_range,
            predecessor_->chain_revision());
        if(!carrier)return Out::failure(*carrier.error());
        auto prepared=attach_rp_pcm_lease(std::move(*carrier.value()),lease);
        timings.carrier=Clock::now()-hashedAt;
        if(controls.cancelled())return fail("RP_DC_CANDIDATE_CANCELLED");
        auto result=Out::success(Materialization{raw_,predecessor_,request_,parameters_,std::move(prepared),
            changed,*observations->first.value(),*observations->second.value(),timings,std::move(coverage),
            std::move(rawDigest),std::move(preparedDigest),std::move(fullTapReadback)});
        if(receipt)*receipt=observed;
        return result;
    }
    // Receipt of an actual successful selector install, not a proposed
    // repair or a persistent ProjectSession record. Weak owners ensure that
    // presentation cannot extend the PCM reservation lifetime.
    class AppliedReceipt final {
    public:
        [[nodiscard]] std::uint64_t revision()const noexcept{return revision_;}
        [[nodiscard]] std::uint64_t request_epoch()const noexcept{return request_epoch_;}
        [[nodiscard]] std::uint64_t source_generation()const noexcept{return source_generation_;}
        [[nodiscard]] core::FrameRange region()const noexcept{return region_;}
        // Exact applied algorithm input, NOT a new detector result.
        // Persisting it requires independent source content identity
        // and a versioned project codec; this value alone grants neither.
        [[nodiscard]] const dsp::DcCorrectionParameters& parameters()const noexcept{return parameters_;}
        [[nodiscard]] const QString& raw_digest()const noexcept{return rawDigest_;}
        [[nodiscard]] const QString& prepared_digest()const noexcept{return preparedDigest_;}
        [[nodiscard]] const std::array<std::uint64_t,2>& changed_samples()const noexcept{return changed_;}
        [[nodiscard]] const std::array<RpChangedCoverage,2>& changed_coverage()const noexcept{return coverage_;}
        [[nodiscard]] const std::array<std::optional<double>,2>& before_means()const noexcept{return before_;}
        [[nodiscard]] const std::array<std::optional<double>,2>& after_means()const noexcept{return after_;}
        [[nodiscard]] bool current(const Selector& selector,const SourceSelectionViewModel& source,
            const Fanout& fanout)const {
            if(QThread::currentThread()!=selector.thread())return false;
            const auto raw=selector.raw_source_snapshot();
            const auto stamp=capture_raw_dc_product_request(source,fanout,revision_,region_);
            const auto rawOwner=raw_.lock();
            const auto preparedOwner=prepared_.lock();
            return raw&&stamp&&rawOwner&&preparedOwner&&raw->pcm==rawOwner&&
                raw->selector_source_epoch==selector_epoch_&&
                stamp.value()->source_generation==source_generation_&&
                stamp.value()->resource.same_resource_identity(raw->resource)&&
                selector.prepared_realization_snapshot()==preparedOwner;
        }
    private:
        friend class RpDcCorrectionCandidate;
        AppliedReceipt(const Selector::RawSourceSnapshot& raw,const Request& request,
            const Materialization& value) noexcept
            :raw_(raw.pcm),prepared_(value.prepared_candidate()),
             selector_epoch_(raw.selector_source_epoch),source_generation_(request.source_generation),
             revision_(request.request_revision),request_epoch_(request.owner_epoch),region_(request.analysis_range),
             parameters_(value.parameters_),changed_(value.changed_samples()),before_(value.before().means_fs),
             after_(value.after().means_fs),coverage_(value.changed_coverage()),
             rawDigest_(value.raw_digest()),preparedDigest_(value.prepared_digest()){}
        std::weak_ptr<const audio::AudioBuffer> raw_;
        std::weak_ptr<const render::RenderResult> prepared_;
        std::uint64_t selector_epoch_,source_generation_,revision_,request_epoch_;
        core::FrameRange region_;
        dsp::DcCorrectionParameters parameters_;
        std::array<std::uint64_t,2> changed_;
        std::array<std::optional<double>,2> before_,after_;
        std::array<RpChangedCoverage,2> coverage_;
        QString rawDigest_,preparedDigest_;
    };
    // Owner-only experimental transaction. A caller must bind the explicit
    // confirmation to this request revision and exact verified candidate;
    // not yet a Product route or an automatic repair decision.
    [[nodiscard]] core::Status commit_inactive_for_owner(Selector& selector,
        const SourceSelectionViewModel& source,const Fanout& fanout,
        const Materialization& value,std::uint64_t confirmed_revision,
        std::optional<AppliedReceipt>* receipt=nullptr)const {
        if(receipt)receipt->reset();
        if(QThread::currentThread()!=selector.thread()||
           confirmed_revision!=request_.request_revision||
           confirmed_revision==0||!value.prepared_candidate()||
           (value.changed_samples()[0]==0&&value.changed_samples()[1]==0)||
           !current(selector,source,fanout,value))
            return core::Status::failure(core::Error{core::ErrorCode::InvalidState,
                "RP_DC_COMMIT_CONFIRMATION_OR_FRESHNESS"});
        const AppliedReceipt evidence{raw_,request_,value};
        const auto installed=selector.install_inactive_rp_prepared_candidate(raw_,predecessor_,
            value.prepared_candidate());
        if(installed&&receipt)*receipt=evidence;
        return installed;
    }
    // Restricted native integration with the physical M18 owner. Validate
    // all existing candidate/selector predicates before revoking the epoch;
    // the checked child then repeats selector checks within the lease.
    // Product must still bind consumer invalidation and explicit consent.
    [[nodiscard]] core::Status commit_exclusive_inactive_for_owner(Selector& selector,
        const SourceSelectionViewModel& source,const Fanout& fanout,
        const Materialization& value,std::uint64_t confirmed_revision,
        std::optional<AppliedReceipt>* receipt=nullptr,
        const std::function<void()>& reconcile={})const {
        if(receipt)receipt->reset();
        if(QThread::currentThread()!=selector.thread()||
           confirmed_revision!=request_.request_revision||!confirmed_revision||
           !value.prepared_candidate()||
           (value.changed_samples()[0]==0&&value.changed_samples()[1]==0)||
           !current(selector,source,fanout,value))
            return core::Status::failure(core::Error{core::ErrorCode::InvalidState,
                "RP_DC_EXCLUSIVE_COMMIT_CONFIRMATION_OR_FRESHNESS"});
        const auto ready=selector.preflight_inactive_rp_prepared_candidate(raw_,predecessor_,
            value.prepared_candidate());
        if(!ready)return ready;
        const auto snapshot=fanout.current_owner_snapshot();
        if(!snapshot||snapshot->epoch!=request_.owner_epoch)
            return core::Status::failure(core::Error{core::ErrorCode::InvalidState,
                "RP_DC_EXCLUSIVE_COMMIT_EPOCH_STALE"});
        const AppliedReceipt evidence{raw_,request_,value};
        const auto installed=fanout.with_exclusive_restore_commit(*snapshot,[&]{
            const auto child=selector.install_inactive_rp_prepared_candidate(raw_,predecessor_,
                value.prepared_candidate());
            // Only the restricted Project adapter supplies a reconciliation
            // callback. It must not throw, admit writes or pump events.
            if(child&&reconcile)reconcile();
            return child;
        });
        if(installed&&receipt)*receipt=evidence;
        return installed;
    }
    // Freshness includes the old PREPARED owner as
    // well as RAW and M18; no stale overwrite of a newer accepted repair.
    [[nodiscard]] bool current(const Selector& selector,const SourceSelectionViewModel& source,
        const Fanout& fanout,const Materialization& value)const {
        if(QThread::currentThread()!=selector.thread()||QThread::currentThread()!=source.thread())return false;
        const auto raw=selector.raw_source_snapshot();
        const auto request=capture_raw_dc_product_request(source,fanout,request_.request_revision,request_.analysis_range);
        return raw&&request&&raw->pcm==raw_.pcm&&value.raw_.pcm==raw_.pcm&&
            raw->selector_source_epoch==raw_.selector_source_epoch&&
            value.raw_.selector_source_epoch==raw_.selector_source_epoch&&
            selector.prepared_realization_snapshot()==predecessor_&&value.predecessor_==predecessor_&&
            value.parameters_==parameters_&&value.request_.analysis_range==request_.analysis_range&&
            value.request_.request_revision==request_.request_revision&&
            value.request_.owner_epoch==request_.owner_epoch&&
            value.request_.source_generation==request_.source_generation&&
            request.value()->owner_epoch==request_.owner_epoch&&
            request.value()->source_generation==request_.source_generation&&
            request.value()->resource.same_resource_identity(request_.resource)&&
            request.value()->native_format==request_.native_format&&
            request.value()->source_range==request_.source_range;
    }
private:
    RpDcCorrectionCandidate(Selector::RawSourceSnapshot raw,
        std::shared_ptr<const render::RenderResult> predecessor,Request request,
        dsp::DcCorrectionParameters parameters)
        :raw_(std::move(raw)),predecessor_(std::move(predecessor)),request_(std::move(request)),parameters_(parameters){}
    Selector::RawSourceSnapshot raw_;
    std::shared_ptr<const render::RenderResult> predecessor_;
    Request request_;
    dsp::DcCorrectionParameters parameters_;
};
} // namespace rgsml::app::internal
