#pragma once
// Isolated canonical native job. No Product publication authority.
#include "l3_canonical_trial_render.hpp"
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
    [[nodiscard]] core::Result<render::RenderResult> execute()const {
        return render_draft(baseline_,candidate_,prepared_->view(),maximum_block_frames_);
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
            exact_draft_current(baseline_,candidate_,owners.frozen_manual,owners.frozen_manual_bindings);
    }
    [[nodiscard]] constexpr bool authorizes_apply()const noexcept{return false;}
private:
    NativeDraftJob(Baseline baseline,CandidateDraft candidate,OfflineProductOwnerStamp stamp,
        std::shared_ptr<const render::RenderResult> prepared,core::FrameCount maximum_block_frames):
        baseline_(std::move(baseline)),candidate_(std::move(candidate)),stamp_(std::move(stamp)),
        prepared_(std::move(prepared)),maximum_block_frames_(maximum_block_frames){}
    Baseline baseline_;
    CandidateDraft candidate_;
    OfflineProductOwnerStamp stamp_;
    std::shared_ptr<const render::RenderResult> prepared_;
    core::FrameCount maximum_block_frames_;
};
} // namespace rgsml::app::l3_automatch::canonical
