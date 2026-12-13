#pragma once
#include "ah_dc_review_replay.hpp"
#include "rp_dc_correction_candidate.hpp"

namespace rgsml::app::internal {

// Narrow first veto candidate: the actual DC applied receipt is mandatory.
// Capture on the existing Qt owner, render on an offline worker with a
// reservation, and reauthenticate on the owner. No install or QML entry.
class RpDcReviewCandidate final {
public:
    using Selector=AuditionSourceSelector;
    using Fanout=RpDcCorrectionCandidate::Fanout;
    using Receipt=RpDcCorrectionCandidate::AppliedReceipt;
    using Plan=ah_insight::ReviewHistory::Plan;
    using Projection=ah_insight::Projection;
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
        return RpDcReviewCandidate{receipt,*raw,predecessor,*stamp.value(),
            std::move(recipe),projection,plan};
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
            std::shared_ptr<const audio::AudioBuffer> raw,Plan plan)
            :carrier_(std::move(carrier)),predecessor_(std::move(predecessor)),
             raw_(std::move(raw)),plan_(std::move(plan)) {}
        std::shared_ptr<const render::RenderResult> carrier_,predecessor_;
        std::shared_ptr<const audio::AudioBuffer> raw_;
        Plan plan_;
    };
    [[nodiscard]] core::Result<Materialization> materialize(const RpPcmLease& lease,
        core::FrameCount block,const std::atomic<bool>* cancellation=nullptr) const
    {
        using Out=core::Result<Materialization>;
        const auto fail=[](const char* reason){return Out::failure(core::Error{
            core::ErrorCode::InvalidState,reason});};
        if(!lease)return fail("AH_DC_REVIEW_LEASE_REQUIRED");
        if(rp_native_pcm_sha256_v1(predecessor_->view(),cancellation)!=recipe_.applied_digest)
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
        return Out::success(Materialization{std::move(retained),predecessor_,raw_.pcm,plan_});
    }
    [[nodiscard]] bool current(const Selector& selector,const SourceSelectionViewModel& source,
        const Fanout& fanout,const Projection& projection,const Materialization& value,
        bool ownerAllows) const
    {
        if(!ownerAllows || !receipt_.current(selector,source,fanout))return false;
        const auto raw=selector.raw_source_snapshot();
        const auto stamp=capture_raw_dc_product_request(source,fanout,receipt_.revision(),receipt_.region());
        const auto rev=projection.revision(plan_.owner);
        return raw && stamp && rev && *rev==plan_.sequence &&
            !projection.has_running_work(plan_.owner) &&
            projection.trace()==projection_.trace() &&
            raw->pcm==raw_.pcm && raw->selector_source_epoch==raw_.selector_source_epoch &&
            raw->resource.same_resource_identity(raw_.resource) &&
            stamp.value()->owner_epoch==stamp_.owner_epoch &&
            stamp.value()->source_generation==stamp_.source_generation &&
            stamp.value()->resource.same_resource_identity(stamp_.resource) &&
            selector.prepared_realization_snapshot()==predecessor_ &&
            value.predecessor_==predecessor_ && value.raw_==raw_.pcm &&
            value.plan_==plan_ && value.carrier_ && value.carrier_->runtime_restore_candidate();
    }
private:
    friend class RpOrdinaryProjectCommit;
    RpDcReviewCandidate(Receipt receipt,Selector::RawSourceSnapshot raw,
        std::shared_ptr<const render::RenderResult> predecessor,dsp::RawDcObservationRequest stamp,
        ah_insight::DcReviewRecipe recipe,Projection projection,Plan plan)
        :receipt_(std::move(receipt)),raw_(std::move(raw)),predecessor_(std::move(predecessor)),
         stamp_(std::move(stamp)),recipe_(std::move(recipe)),projection_(std::move(projection)),
         plan_(std::move(plan)) {}
    Receipt receipt_;
    Selector::RawSourceSnapshot raw_;
    std::shared_ptr<const render::RenderResult> predecessor_;
    dsp::RawDcObservationRequest stamp_;
    ah_insight::DcReviewRecipe recipe_;
    Projection projection_;
    Plan plan_;
};

} // namespace rgsml::app::internal
