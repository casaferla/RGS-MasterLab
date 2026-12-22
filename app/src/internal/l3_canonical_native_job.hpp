#pragma once
// Isolated canonical native job. No Product publication authority.
#include "l3_canonical_trial_render.hpp"
#include "l3_canonical_ordinary_additions.hpp"
#include "l3_m10_p2_bound_native_worker_score.hpp"

namespace rgsml::app::l3_automatch::canonical {
class NativeDraftJob final {
public:
    [[nodiscard]] static std::optional<NativeDraftJob> create(
        const Baseline& baseline,const CandidateDraft& candidate,
        const m10_frozen::P2NativeProductWorkerScope& owners) {
        if(!owners.current_qt_product_epoch_and_m09_m11_attested||
           !owners.current_owner.populated()||!owners.current_prepared||
           baseline.registry!=owners.frozen_registry||
           !exact_draft_current(baseline,candidate,owners.frozen_manual,owners.frozen_manual_bindings)||
           owners.maximum_block_frames.value()<=0)return {};
        const auto src=owners.current_prepared->view();
        if(src.absolute_start_frame().value()!=0||src.frame_count().value()<=0||
           src.timebase().frame_domain_id()!=audio::FrameDomainId::SOURCE_PROCESSING_RATE)return {};
        return NativeDraftJob{baseline,candidate,owners.current_owner,owners.current_prepared,owners.maximum_block_frames};
    }
    // Private diagnostic topology experiment. Reuse the exact same
    // NativeDraftJob, analyzer, ticket and safety paths; this overload
    // never passes the existing fixed-topology Apply preflight.
    [[nodiscard]] static std::optional<NativeDraftJob> create_additions(
        const Baseline& baseline,std::span<const OrdinaryAddition> additions,
        const m10_frozen::P2NativeProductWorkerScope& owners,
        std::span<const core::Uuid> protected_ids={}) {
        if(!owners.current_qt_product_epoch_and_m09_m11_attested||
           !owners.current_owner.populated()||!owners.current_prepared||
           baseline.registry!=owners.frozen_registry||
           !baseline.matches(owners.frozen_manual,owners.frozen_manual_bindings)||
           !baseline.matches(baseline.chain,baseline.bindings)||owners.maximum_block_frames.value()<=0)return {};
        const auto src=owners.current_prepared->view();
        if(src.absolute_start_frame().value()!=0||src.frame_count().value()<=0||
           src.timebase().frame_domain_id()!=audio::FrameDomainId::SOURCE_PROCESSING_RATE)return {};
        auto staged=stage_ordinary_additions(baseline.registry,baseline.chain,baseline.bindings,additions,protected_ids);
        if(!staged||staged->before_identity!=baseline.graph_identity)return {};
        CandidateDraft candidate{staged->registry,std::move(staged->chain),std::move(staged->bindings),
            std::move(staged->before_identity),std::move(staged->after_identity)};
        return NativeDraftJob{baseline,std::move(candidate),owners.current_owner,
            owners.current_prepared,owners.maximum_block_frames,true};
    }
    // A verified graph may be carried across worker, review and readback
    // without recreating identities or trusting a different proposal.
    [[nodiscard]] static std::optional<NativeDraftJob> recreate_additions(
        const Baseline& baseline,const CandidateDraft& candidate,
        const m10_frozen::P2NativeProductWorkerScope& owners,
        std::span<const core::Uuid> protected_ids={}) {
        if(candidate.registry!=baseline.registry||candidate.baseline_identity!=baseline.graph_identity)return {};
        const auto adds=reconstruct_ordinary_additions(baseline.registry,baseline.chain,baseline.bindings,
            candidate.chain,candidate.bindings,protected_ids);
        if(!adds)return {};
        auto job=create_additions(baseline,*adds,owners,protected_ids);
        if(!job||job->candidate().candidate_identity!=candidate.candidate_identity)return {};
        return job;
    }
    [[nodiscard]] static std::optional<NativeDraftJob> recreate(
        const Baseline& baseline,const CandidateDraft& candidate,
        const m10_frozen::P2NativeProductWorkerScope& owners) {
        if(candidate.chain.instances().size()>baseline.chain.instances().size())
            return recreate_additions(baseline,candidate,owners);
        return create(baseline,candidate,owners);
    }
    [[nodiscard]] core::Result<render::RenderResult> execute()const {
        if(!additions_only_)return render_draft(baseline_,candidate_,prepared_->view(),maximum_block_frames_);
        using R=core::Result<render::RenderResult>;
        if(!additions_identity_current())
            return R::failure(core::Error{core::ErrorCode::InvalidState,"CANONICAL_ADDITIONS_IDENTITY_MISMATCH"});
        const auto source=prepared_->view();
        auto request=render::RenderRequest::create(source,source.absolute_range(),
            candidate_.chain,candidate_.bindings,maximum_block_frames_);
        if(!request)return R::failure(*request.error());
        return render::render_preview(*request.value(),*candidate_.registry);
    }
    [[nodiscard]] bool result_has_expected_scope(const render::RenderResult& result)const noexcept {
        const auto view=result.view(),source=prepared_->view();
        const auto nodes=candidate_.chain.instances();
        const auto& signatures=result.signatures();
        if(view.absolute_range()!=source.absolute_range()||view.format()!=source.format()||
           view.timebase().frame_domain_id()!=source.timebase().frame_domain_id()||
           result.chain_revision()!=candidate_.chain.revision()||signatures.size()!=nodes.size())return false;
        for(std::size_t i=0;i<nodes.size();++i) {
            const auto& node=nodes[i];const auto& sig=signatures[i];
            if(sig.instance_id!=node.instance_id()||sig.type_id!=node.module_type_id()||
               sig.disposition!=(node.active()?render::ModuleExecutionDisposition::PROCESSED:
                   render::ModuleExecutionDisposition::BYPASS_IDENTITY))return false;
        }
        return true;
    }
    [[nodiscard]] const CandidateDraft& candidate()const noexcept{return candidate_;}
    [[nodiscard]] const OfflineProductOwnerStamp& owner_stamp()const noexcept{return stamp_;}
    [[nodiscard]] bool still_current(const m10_frozen::P2NativeProductWorkerScope& owners)const {
        return owners.current_qt_product_epoch_and_m09_m11_attested&&stamp_==owners.current_owner&&
            prepared_==owners.current_prepared&&maximum_block_frames_==owners.maximum_block_frames&&
            baseline_.registry==owners.frozen_registry&&
            (additions_only_?(baseline_.matches(owners.frozen_manual,owners.frozen_manual_bindings)&&additions_identity_current()):
             exact_draft_current(baseline_,candidate_,owners.frozen_manual,owners.frozen_manual_bindings));
    }
    [[nodiscard]] constexpr bool authorizes_apply()const noexcept{return false;}
private:
    NativeDraftJob(Baseline baseline,CandidateDraft candidate,OfflineProductOwnerStamp stamp,
        std::shared_ptr<const render::RenderResult> prepared,core::FrameCount maximum_block_frames,
        bool additions_only=false):
        baseline_(std::move(baseline)),candidate_(std::move(candidate)),stamp_(std::move(stamp)),
        prepared_(std::move(prepared)),maximum_block_frames_(maximum_block_frames),additions_only_(additions_only){}
    [[nodiscard]] bool additions_identity_current()const {
        if(!additions_only_||!baseline_.registry||candidate_.registry!=baseline_.registry||
           !baseline_.matches(baseline_.chain,baseline_.bindings)||
           candidate_.baseline_identity!=baseline_.graph_identity||
           candidate_.chain.revision()!=baseline_.chain.revision()+1U||
           candidate_.chain.instances().size()<=baseline_.chain.instances().size())return false;
        const auto exact=m10_frozen::exact_native_graph_content(candidate_.chain,candidate_.bindings,*candidate_.registry);
        return exact&&*exact==candidate_.candidate_identity;
    }
    Baseline baseline_;
    CandidateDraft candidate_;
    OfflineProductOwnerStamp stamp_;
    std::shared_ptr<const render::RenderResult> prepared_;
    core::FrameCount maximum_block_frames_;
    bool additions_only_{};
};
} // namespace rgsml::app::l3_automatch::canonical
