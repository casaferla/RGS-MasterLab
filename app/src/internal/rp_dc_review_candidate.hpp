#pragma once
#include "ah_dc_review_replay.hpp"
#include "rp_dc_correction_candidate.hpp"

namespace rgsml::app::internal {

// Single-DC review candidate. The first veto requires an actual applied
// receipt; later decisions require the exact successor receipt issued by
// the physical commit. Offline worker, existing RP lease, no QML entry.
class RpDcReviewCandidate final {
public:
    using Selector=AuditionSourceSelector;
    using Fanout=RpDcCorrectionCandidate::Fanout;
    using Receipt=RpDcCorrectionCandidate::AppliedReceipt;
    using Plan=ah_insight::ReviewHistory::Plan;
    using Projection=ah_insight::Projection;
    using History=ah_insight::ReviewHistory;

    // Issued only by the actual successful physical review transaction.
    // Keep recipe and identity, never keep an old PCM reservation alive.
    class Continuation final {
    public:
        Continuation(const Continuation&)=delete;
        Continuation& operator=(const Continuation&)=delete;
    private:
        friend class RpOrdinaryProjectCommit;
        friend class RpDcReviewCandidate;
        Continuation(ah_insight::DcReviewRecipe recipe,
            const Selector::RawSourceSnapshot& raw,
            const std::shared_ptr<const render::RenderResult>& prepared,
            ah_insight::Id epoch,ah_insight::Id sourceGeneration,
            ah_insight::Id requestRevision,ah_insight::Id revision,
            const Projection& projection,const History& history)
            :recipe_(std::move(recipe)),raw_(raw.pcm),prepared_(prepared),
             selectorEpoch_(raw.selector_source_epoch),epoch_(epoch),
             sourceGeneration_(sourceGeneration),requestRevision_(requestRevision),
             revision_(revision),projection_(&projection),history_(&history) {}
        ah_insight::DcReviewRecipe recipe_;
        std::weak_ptr<const audio::AudioBuffer> raw_;
        std::weak_ptr<const render::RenderResult> prepared_;
        ah_insight::Id selectorEpoch_,epoch_,sourceGeneration_,requestRevision_,revision_;
        const Projection* projection_;
        const History* history_;
    };
    using ContinuationPtr=std::shared_ptr<const Continuation>;

    [[nodiscard]] static std::optional<RpDcReviewCandidate> capture(
        const Receipt& receipt,const Selector& selector,const SourceSelectionViewModel& source,
        const Fanout& fanout,const Projection& projection,const Plan& plan,bool ownerAllows)
    {
        if(!ownerAllows || !receipt.current(selector,source,fanout) ||
           plan.action!=ah_insight::ReviewHistory::Action::veto ||
           plan.changes.size()!=1 || !plan.retained_in_original_order.empty() ||
           !plan.changes.front().retained_before || plan.changes.front().retained_after)
            return {};
        const auto entries=projection.review_entries(plan.owner);
        const auto revision=projection.revision(plan.owner);
        if(!entries || entries->size()!=1 || !revision || *revision!=plan.sequence ||
           projection.has_running_work(plan.owner))return {};
        const auto& e=entries->front().event;
        if(e.instance!=plan.changes.front().instance ||
           e.stage!=ah_insight::Stage::intervention_applied || !e.region)return {};
        const auto raw=selector.raw_source_snapshot();
        const auto predecessor=selector.prepared_realization_snapshot();
        const auto stamp=capture_raw_dc_product_request(source,fanout,receipt.revision(),receipt.region());
        if(!raw || !raw->pcm || !predecessor || !predecessor->runtime_restore_candidate() ||
           !stamp || stamp.value()->source_generation!=receipt.source_generation() ||
           !raw->resource.same_resource_identity(stamp.value()->resource) ||
           raw->pcm->view().format()!=stamp.value()->native_format ||
           raw->pcm->view().absolute_range()!=stamp.value()->source_range ||
           predecessor->view().format()!=stamp.value()->native_format ||
           predecessor->view().absolute_range()!=stamp.value()->source_range)return {};
        const auto scope=receipt.region();
        if(scope.begin().value()<0 || scope.end().value()<=scope.begin().value() ||
           e.region->first!=static_cast<ah_insight::Id>(scope.begin().value()) ||
           e.region->end!=static_cast<ah_insight::Id>(scope.end().value()))return {};
        ah_insight::Id mask=0, changed=0;
        for(std::size_t c=0;c<stamp.value()->native_format.channel_count();++c) {
            if(receipt.parameters().stored_offset(c)!=0.0)mask|=ah_insight::Id{1}<<c;
            if(receipt.changed_samples()[c]>0)changed|=ah_insight::Id{1}<<c;
        }
        if(!mask || mask!=changed || mask!=e.region->channel_mask)return {};
        ah_insight::DcReviewRecipe recipe{plan.owner,e.instance,e.mapping,
            stamp.value()->native_format,stamp.value()->source_range,scope,
            receipt.parameters(),receipt.raw_digest(),receipt.prepared_digest()};
        return RpDcReviewCandidate{*raw,predecessor,*stamp.value(),
            std::move(recipe),projection,plan};
    }

    [[nodiscard]] static std::optional<RpDcReviewCandidate> capture_next(
        const Continuation& continuation,const Selector& selector,const SourceSelectionViewModel& source,
        const Fanout& fanout,const Projection& projection,const History& history,
        const Plan& plan,bool ownerAllows)
    {
        if(!ownerAllows || QThread::currentThread()!=selector.thread() ||
           QThread::currentThread()!=source.thread() ||
           continuation.projection_!=&projection || continuation.history_!=&history ||
           !history.owns_projection(projection) || !history.current() ||
           plan.owner!=continuation.recipe_.owner || plan.sequence!=continuation.revision_ ||
           plan.changes.size()!=1 ||
           plan.changes.front().instance!=continuation.recipe_.instance ||
           plan.changes.front().retained_before==plan.changes.front().retained_after)
            return {};
        const auto entries=projection.review_entries(plan.owner);
        const auto revision=projection.revision(plan.owner);
        if(!entries || entries->size()!=1 || !revision || *revision!=plan.sequence ||
           projection.has_running_work(plan.owner))return {};
        const auto& e=entries->front().event;
        if(e.instance!=continuation.recipe_.instance || e.mapping!=continuation.recipe_.mapping ||
           (e.stage!=ah_insight::Stage::review_veto_committed)!=plan.changes.front().retained_before)
            return {};
        const auto raw=selector.raw_source_snapshot();
        const auto predecessor=selector.prepared_realization_snapshot();
        const auto stamp=capture_raw_dc_product_request(source,fanout,
            continuation.requestRevision_,continuation.recipe_.scope);
        if(!raw || !raw->pcm || !predecessor || !predecessor->runtime_restore_candidate() ||
           continuation.raw_.lock()!=raw->pcm || continuation.prepared_.lock()!=predecessor ||
           raw->selector_source_epoch!=continuation.selectorEpoch_ || !stamp ||
           // Readback provenance may survive pure target switches only.
           // The new candidate captures the CURRENT epoch; commit still
           // requires exact equality to that epoch and parked transport.
           !fanout.only_audition_switches_since(continuation.epoch_) ||
           stamp.value()->source_generation!=continuation.sourceGeneration_ ||
           !raw->resource.same_resource_identity(stamp.value()->resource) ||
           stamp.value()->native_format!=continuation.recipe_.format ||
           stamp.value()->source_range!=continuation.recipe_.full ||
           raw->pcm->view().format()!=continuation.recipe_.format ||
           raw->pcm->view().absolute_range()!=continuation.recipe_.full ||
           predecessor->view().format()!=continuation.recipe_.format ||
           predecessor->view().absolute_range()!=continuation.recipe_.full)return {};
        return RpDcReviewCandidate{*raw,predecessor,*stamp.value(),
            continuation.recipe_,projection,plan,&history};
    }
    [[nodiscard]] Selector::RawAllocationRequest allocation_request() const {
        return {raw_.resource,raw_.selector_source_epoch,recipe_.format,
            raw_.pcm->view().frame_count(),RpPcmPhase::before_prepared_replacement,0};
    }
    class Materialization final {
    public:
        [[nodiscard]] const std::shared_ptr<const render::RenderResult>& carrier() const noexcept {
            return carrier_;
        }
    private:
        friend class RpDcReviewCandidate;
        Materialization(std::shared_ptr<const render::RenderResult> carrier,
            std::shared_ptr<const render::RenderResult> predecessor,
            std::shared_ptr<const audio::AudioBuffer> raw,Plan plan,
            std::shared_ptr<const void> identity)
            :carrier_(std::move(carrier)),predecessor_(std::move(predecessor)),
             raw_(std::move(raw)),plan_(std::move(plan)),identity_(std::move(identity)) {}
        std::shared_ptr<const render::RenderResult> carrier_,predecessor_;
        std::shared_ptr<const audio::AudioBuffer> raw_;
        Plan plan_;
        std::shared_ptr<const void> identity_;
    };
    // Read-only, leased pair. No transport authority, no history write.
    // Revalidate the exact candidate before handing the views to a sink.
    class AuditionPair final {
    public:
        [[nodiscard]] const std::shared_ptr<const render::RenderResult>& with_intervention()const noexcept{return with_;}
        [[nodiscard]] const std::shared_ptr<const render::RenderResult>& without_intervention()const noexcept{return without_;}
        [[nodiscard]] ah_insight::RunKey owner()const noexcept{return owner_;}
        [[nodiscard]] ah_insight::Id instance()const noexcept{return instance_;}
        [[nodiscard]] core::FrameRange scope()const noexcept{return scope_;}
    private:
        friend class RpDcReviewCandidate;
        AuditionPair(std::shared_ptr<const render::RenderResult> with,
            std::shared_ptr<const render::RenderResult> without,ah_insight::RunKey owner,
            ah_insight::Id instance,core::FrameRange scope,std::shared_ptr<const void> identity)
            :with_(std::move(with)),without_(std::move(without)),owner_(owner),
             instance_(instance),scope_(scope),identity_(std::move(identity)){}
        std::shared_ptr<const render::RenderResult> with_,without_;
        ah_insight::RunKey owner_;
        ah_insight::Id instance_;
        core::FrameRange scope_;
        std::shared_ptr<const void> identity_;
    };
    [[nodiscard]] core::Result<Materialization> materialize(const RpPcmLease& lease,
        core::FrameCount block,const std::atomic<bool>* cancellation=nullptr) const
    {
        using Out=core::Result<Materialization>;
        const auto fail=[](const char* reason){return Out::failure(core::Error{
            core::ErrorCode::InvalidState,reason});};
        if(!lease)return fail("AH_DC_REVIEW_LEASE_REQUIRED");
        const auto& expectedBefore=plan_.changes.front().retained_before
            ? recipe_.applied_digest : recipe_.raw_digest;
        if(rp_native_pcm_sha256_v1(predecessor_->view(),cancellation)!=expectedBefore)
            return fail("AH_DC_REVIEW_PREDECESSOR_DIGEST");
        auto pcm=ah_insight::replay_single_dc_review(recipe_,plan_,projection_,
            raw_.pcm->view(),block,cancellation);
        if(!pcm)return Out::failure(*pcm.error());
        auto carrier=render::RenderResult::wrap_native_prepared_candidate(
            std::move(*pcm.value()),recipe_.format,recipe_.full,predecessor_->chain_revision());
        if(!carrier)return Out::failure(*carrier.error());
        auto retained=attach_rp_pcm_lease(std::move(*carrier.value()),lease);
        if(!retained || (cancellation&&cancellation->load(std::memory_order_acquire)))
            return fail("AH_DC_REVIEW_CANCELLED");
        return Out::success(Materialization{std::move(retained),predecessor_,raw_.pcm,plan_,identity_});
    }
    [[nodiscard]] bool current(const Selector& selector,const SourceSelectionViewModel& source,
        const Fanout& fanout,const Projection& projection,const Materialization& value,
        bool ownerAllows) const
    {
        if(!ownerAllows || QThread::currentThread()!=selector.thread() ||
           QThread::currentThread()!=source.thread())return false;
        const auto raw=selector.raw_source_snapshot();
        const auto stamp=capture_raw_dc_product_request(source,fanout,
            stamp_.request_revision,recipe_.scope);
        const auto rev=projection.revision(plan_.owner);
        return &projection==projectionOwner_ && raw && stamp && rev && *rev==plan_.sequence &&
            !projection.has_running_work(plan_.owner) &&
            projection.trace()==projection_.trace() &&
            raw->pcm==raw_.pcm && raw->selector_source_epoch==raw_.selector_source_epoch &&
            raw->resource.same_resource_identity(raw_.resource) &&
            stamp.value()->owner_epoch==stamp_.owner_epoch &&
            stamp.value()->source_generation==stamp_.source_generation &&
            stamp.value()->resource.same_resource_identity(stamp_.resource) &&
            selector.prepared_realization_snapshot()==predecessor_ &&
            value.predecessor_==predecessor_ && value.raw_==raw_.pcm &&
            value.plan_==plan_ && value.identity_==identity_ &&
            value.carrier_ && value.carrier_->runtime_restore_candidate();
    }
    [[nodiscard]] bool history_current(const Projection& projection,const History& history)const{
        return &projection==projectionOwner_ && (!historyOwner_||historyOwner_==&history) &&
            history.owns_projection(projection)&&history.current();
    }
    [[nodiscard]] std::optional<AuditionPair> audition_pair(
        const Selector& selector,const SourceSelectionViewModel& source,const Fanout& fanout,
        const Projection& projection,const History& history,const Materialization& value,
        bool explicitChoice,bool ownerAllows)const
    {
        if(!explicitChoice||!history_current(projection,history)||
           !current(selector,source,fanout,projection,value,ownerAllows))return {};
        // Materialize verified both predecessor and replayed PCM digests,
        // under the exact candidate identity. Keep both immutable owners.
        const bool retained=plan_.changes.front().retained_before;
        return AuditionPair{retained?predecessor_:value.carrier_,
            retained?value.carrier_:predecessor_,recipe_.owner,recipe_.instance,
            recipe_.scope,identity_};
    }
    [[nodiscard]] bool audition_pair_current(const Selector& selector,
        const SourceSelectionViewModel& source,const Fanout& fanout,const Projection& projection,
        const History& history,const Materialization& value,const AuditionPair& pair,
        bool ownerAllows)const
    {
        const auto expected=audition_pair(selector,source,fanout,projection,history,value,true,ownerAllows);
        return expected&&pair.identity_==identity_&&pair.with_==expected->with_&&
            pair.without_==expected->without_;
    }
private:
    friend class RpOrdinaryProjectCommit;
    RpDcReviewCandidate(Selector::RawSourceSnapshot raw,
        std::shared_ptr<const render::RenderResult> predecessor,dsp::RawDcObservationRequest stamp,
        ah_insight::DcReviewRecipe recipe,const Projection& projection,Plan plan,
        const History* history=nullptr)
        :raw_(std::move(raw)),predecessor_(std::move(predecessor)),
         stamp_(std::move(stamp)),recipe_(std::move(recipe)),projection_(projection),
         plan_(std::move(plan)),projectionOwner_(&projection),historyOwner_(history),
         identity_(std::make_shared<const int>(0)) {}
    Selector::RawSourceSnapshot raw_;
    std::shared_ptr<const render::RenderResult> predecessor_;
    dsp::RawDcObservationRequest stamp_;
    ah_insight::DcReviewRecipe recipe_;
    Projection projection_;
    Plan plan_;
    const Projection* projectionOwner_;
    const History* historyOwner_;
    std::shared_ptr<const void> identity_;
};

} // namespace rgsml::app::internal
